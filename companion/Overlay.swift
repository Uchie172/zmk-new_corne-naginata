import AppKit
import WebKit

final class Overlay: NSObject, WKNavigationDelegate {
    private let defaults = UserDefaults.standard
    private let panel = NSPanel(contentRect: NSRect(x:0,y:0,width:1000,height:470),
                                styleMask:[.borderless,.nonactivatingPanel], backing:.buffered, defer:false)
    private let web: WKWebView = {
        let configuration = WKWebViewConfiguration()
        configuration.websiteDataStore = .nonPersistent()
        return WKWebView(frame:.zero,configuration:configuration)
    }()
    private var loaded = false
    private var showTask: DispatchWorkItem?
    private var cached: Bytes?
    private var smart: UInt8 = 0
    private var appName = ""
    private var generation = 0
    private var entered = ProcessInfo.processInfo.systemUptime
    private var compact = false
    private var staged: Bool { defaults.bool(forKey:"overlayStaged") }
    private var size: Int { defaults.integer(forKey:"overlaySize") }
    private var opacity: Int { defaults.integer(forKey:"overlayOpacity") }
    var indicate: ((String, NSColor) -> Void)?
    private var fade: Timer?
    private var policy: Int { defaults.integer(forKey:"overlayPolicy") }
    var enabled: Bool { policy != 2 }
    var changed: (() -> Void)?
    let menu = NSMenu()
    private let state = NSMenuItem(title:"対応FWの接続待ち",action:nil,keyEquivalent:"")

    override init() {
        super.init()
        defaults.register(defaults:["overlaySize":70,"overlayOpacity":90])
        panel.isOpaque=false
        panel.backgroundColor = .clear
        panel.hasShadow=false
        panel.level = .floating
        panel.ignoresMouseEvents=true
        panel.collectionBehavior = [.canJoinAllSpaces,.fullScreenAuxiliary,.ignoresCycle]
        panel.hidesOnDeactivate=false
        web.setValue(false,forKey:"drawsBackground")
        panel.contentView=web
        web.navigationDelegate=self
        menu.addItem(state)
        for (i,name) in ["AUTO　モードに連動","PIN　常に表示","OFF　非表示","AUTO で段階表示"].enumerated() {
            if i==0 || i==3 { menu.addItem(.separator()) }
            let item=menu.addItem(withTitle:name,action:#selector(selectItem(_:)),keyEquivalent:"")
            item.target=self
            item.tag=i+1
        }
        for (title,base,values) in [("サイズ",100,[50,60,70,80,90,100]),("不透明度",300,[30,40,50,60,70,80,90,100])] {
            let group=NSMenu()
            for value in values {
                let item=group.addItem(withTitle:"\(value)%",action:#selector(selectItem(_:)),keyEquivalent:"")
                item.target=self
                item.tag=base+value
            }
            menu.addItem(withTitle:title,action:nil,keyEquivalent:"").submenu=group
        }
        checks()
        do {
            func read(_ name:String) throws -> String {
                try String(contentsOf:Bundle.main.resourceURL!.appendingPathComponent(name),encoding:.utf8)
            }
            let source=try read("Sadie-Overlay.html")
            let head=source.components(separatedBy:"<script>")[0]
            let js=source.components(separatedBy:"<script>")[1].components(separatedBy:"const initial=")[0]
                .replacingOccurrences(of:"\nlandscape()",with:"")
            let style="""
            <style>
            html,body{background:transparent!important;height:100%;min-height:0;overflow:hidden}
            canvas,header,nav,.tools,#help,#pin,#close{display:none!important}
            main{width:100%;padding:0;margin:0}
            #glass{box-shadow:inset 0 1px #ffffff18}
            #strip{display:none}
            .compact #glass{display:none}
            .compact #strip{display:flex;align-items:center;gap:14px;height:62px;border-radius:19px;padding:0 20px;background:#161f30ee;border:1px solid #ffffff44;white-space:nowrap;font-size:18px}
            #strip b{color:var(--a);margin-right:auto;font-size:20px}
            #strip kbd{margin-right:6px;font-size:16px}
            .key.live i{font-size:2.38cqw}.list button{font-size:13px}
            #chip{max-width:42%;overflow:hidden;white-space:nowrap}
            footer{white-space:nowrap;flex-wrap:nowrap}#detail{font-size:12px}
            </style>
            """
            let script=try js+"\nconst reference="+read("OverlayReference.json")+";\n"+read("OverlayLayout.js")+"\n"+read("Overlay.js")
            web.loadHTMLString(head+style+"<script>"+script+"</script></html>",baseURL:nil)
        } catch { state.title="画面ファイルを読み込めません" }
        NotificationCenter.default.addObserver(self,selector:#selector(reposition),name:NSApplication.didChangeScreenParametersNotification,object:nil)
    }
    func webView(_ webView: WKWebView,didFinish navigation:WKNavigation!) {
        loaded=true
        render()
    }
    func webViewWebContentProcessDidTerminate(_ webView: WKWebView) {
        loaded=false
        panel.orderOut(nil)
        webView.reload()
    }
    func checks() {
        for item in menu.items {
            if item.tag>0 { item.state = (item.tag==4 ? staged : item.tag==policy+1) ? .on : .off }
            for choice in item.submenu?.items ?? [] {
                choice.state = choice.tag == (choice.tag>300 ? 300+opacity : 100+size) ? .on : .off
            }
        }
        if !enabled { state.title="オーバーレイ停止中" }
    }
    @objc func selectItem(_ item:NSMenuItem) {
        let was=enabled
        if item.tag<=3 { defaults.set(item.tag-1,forKey:"overlayPolicy") }
        else if item.tag==4 { defaults.set(!staged,forKey:"overlayStaged") }
        else if item.tag>300 { defaults.set(item.tag-300,forKey:"overlayOpacity") }
        else { defaults.set(item.tag-100,forKey:"overlaySize") }
        if was != enabled { reset(); changed?() }
        checks()
        render()
    }
    func reset() {
        cached=nil
        fade?.invalidate()
        indicate?("",.labelColor)
        generation+=1
        showTask?.cancel()
        panel.orderOut(nil)
        state.title=enabled ? "対応FWの接続待ち" : "オーバーレイ停止中"
    }
    func update(_ data:Bytes, app:String, smart:UInt8) {
        guard enabled, data.count==198, data[0]==1 else { return }
        guard data[2]&1==0,[0,1,2,3,4,5,6,7,13,14,19].contains(data[1]) else {
            reset();state.title="Macレイヤー待ち";return
        }
        state.title="接続中　·　レイヤー \(data[1])"
        let newMode=cached?[1] != data[1] || (cached?[2] ?? 0)&16 != data[2]&16
        if newMode { entered=ProcessInfo.processInfo.systemUptime }
        let opt=data[2]&16 != 0
        let layer=opt || data[1]==19 ? 13 : Int(data[1])
        let labels=[0:"",1:"薙",2:"NUM",3:"FN",4:"NAV",5:"WEB",6:"AV",7:"SET",13:opt ? "OPT":"MOD",14:"NUM"]
        let colors:[Int:NSColor]=[2:.systemOrange,3:.systemPurple,4:.systemCyan,5:.systemGreen,6:.systemYellow,7:.systemRed,13:.systemBlue,14:.systemOrange]
        let pink=(layer==2 || layer==14) && data[2]&8 != 0
        indicate?(labels[layer] ?? "",pink ? .systemPink : colors[layer] ?? .labelColor)
        let same=cached==data && appName==app && self.smart==smart
        cached=data
        self.smart=smart
        appName=app
        if !same { render() }
    }
    @objc func reposition() {
        guard let screen=NSScreen.screens.first(where:{$0.frame.contains(NSEvent.mouseLocation)}) ?? NSScreen.main else { return }
        let f=screen.visibleFrame
        let width:CGFloat=compact ? 840 : 1000
        let h:CGFloat=compact ? 64 : 470
        let scale=min(CGFloat(size)/100,(f.width-36)/width,(f.height-36)/h)
        let height=h*scale
        let y=f.maxY-height-18
        panel.setFrame(NSRect(x:f.maxX-width*scale-18,y:y,width:width*scale,height:height),display:true)
        web.pageZoom=scale
    }
    private func hide(animated:Bool=false) {
        guard animated,panel.isVisible else { panel.orderOut(nil);return }
        let start=panel.alphaValue
        let time=ProcessInfo.processInfo.systemUptime
        fade=Timer.scheduledTimer(withTimeInterval:1.0/30,repeats:true) { [weak self] timer in
            guard let self else { timer.invalidate();return }
            let remaining=max(0,1-(ProcessInfo.processInfo.systemUptime-time)/0.2)
            self.panel.alphaValue=start*remaining
            if remaining<=0 { timer.invalidate();self.panel.orderOut(nil) }
        }
    }
    private func schedule(_ seconds:Double) {
        let job=DispatchWorkItem { [weak self] in self?.render() }
        showTask=job
        DispatchQueue.main.asyncAfter(deadline:.now()+seconds,execute:job)
    }
    private func render() {
        generation+=1
        let token=generation
        showTask?.cancel()
        fade?.invalidate()
        guard enabled,loaded,let data=cached else { hide();return }
        let layer=Int(data[1]), option=data[2]&16 != 0
        let elapsed=ProcessInfo.processInfo.systemUptime-entered
        let peek=data[2]&64 != 0
        compact=false
        let edit=layer==1 ? Int(data[5] >> 5) : 0
        if policy==0 && !peek && !(1...4).contains(edit) {
            if !option && [0,1,13,19].contains(layer) { hide();return }
            if [5,6].contains(layer) {
                if elapsed>=2 { hide(animated:true);return }
                compact=staged
                schedule(2-elapsed)
            } else if layer != 7 {
                if elapsed<0.5 { hide();schedule(0.5-elapsed);return }
                if staged && elapsed<1.5 { compact=true;schedule(1.5-elapsed) }
            }
        }
        let ids = stride(from:6,to:198,by:4).map { i in
            (0..<4).reduce(0) { $0 | (Int(data[i+$1]) << (8*$1)) }
        }
        let args:[String:Any]=["edit":edit,"layer":layer,"flags":Int(data[2]),"action":Int(data[3]),
                               "profile":Int(data[4]),"bindings":ids,"app":appName,"smart":Int(smart)]
        reposition()
        panel.alphaValue=CGFloat(opacity)/100
        web.callAsyncJavaScript("live(packet); showStrip(small)",arguments:["packet":args,"small":compact],in:nil,in:.page) { [weak self] result in
            guard let self,token==self.generation else { return }
            if case .failure = result { self.state.title="描画エラー";self.panel.orderOut(nil);return }
            self.panel.orderFrontRegardless()
        }
    }
}
