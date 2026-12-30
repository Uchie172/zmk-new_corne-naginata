import AppKit
import WebKit
typealias Bytes=[UInt8]
let app=NSApplication.shared
app.setActivationPolicy(.accessory)
let overlay=Overlay()
let ref=try! JSONSerialization.jsonObject(with: Data(contentsOf: Bundle.main.url(forResource:"OverlayReference",withExtension:"json")!)) as! [String:Any]
func send(_ layer:Int,_ flags:UInt8=0,_ name:String="Safari"){
    var data:Bytes=[1,UInt8(layer),flags,0,0,0]
    for var id in ref[String(layer)] as! [UInt32] { withUnsafeBytes(of:&id){ data.append(contentsOf:$0) } }
    overlay.update(data,app:name,smart:2)
}
func check(_ expected:Bool,_ small:Bool=false){
 guard let window=app.windows.first(where:{$0.contentView is WKWebView}) else {exit(4)}
 print(expected,small,window.isVisible,window.frame)
 if window.isVisible != expected { exit(5) }
 if expected {
    guard let f=window.screen?.visibleFrame, abs(f.maxX-window.frame.maxX-18)<2, abs(f.maxY-window.frame.maxY-18)<2, small==(window.frame.height<80),window.ignoresMouseEvents else {exit(6)}
 }
}
func after(_ t:Double,_ job:@escaping ()->Void){DispatchQueue.main.asyncAfter(deadline:.now()+t,execute:job)}
after(1){ send(5) }
after(1.7){check(true);send(5,0,"Finder")}
after(3.4){check(false);send(5,64)}
after(3.7){check(true);send(5)}
after(4.1){check(false);send(2,4)}
after(4.35){check(false)}
after(4.88){check(true);send(0)}
after(5.1){check(false);UserDefaults.standard.register(defaults:["overlayStaged":true]);send(4)}
after(6.1){check(true,true)}
after(6.9){check(true);send(7)}
after(9.2){check(true);print("OK");exit(0)}
app.run()
