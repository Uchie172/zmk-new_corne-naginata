import AppKit
import WebKit
typealias Bytes=[UInt8]
let app=NSApplication.shared
app.setActivationPolicy(.accessory)
UserDefaults.standard.register(defaults:["overlayPolicy":1])
let overlay=Overlay()
let ref=try! JSONSerialization.jsonObject(with: Data(contentsOf: Bundle.main.url(forResource:"OverlayReference",withExtension:"json")!)) as! [String:Any]
var ids=ref["5"] as! [UInt32]
ids.swapAt(14,15)
var data:Bytes=[1,5,0,0,0,0]
for var id in ids { withUnsafeBytes(of:&id){ data.append(contentsOf:$0) } }
overlay.update(data,app:"Safari",smart:2)
DispatchQueue.main.asyncAfter(deadline:.now()+3){
 print(overlay.menu.items[0].title)
 guard let window=app.windows.first(where:{$0.contentView is WKWebView}),let web=window.contentView as? WKWebView else {exit(4)}
 web.evaluateJavaScript("""
 (()=>{
 const val=document.querySelector('[data-k="A"] i')?.textContent
 const full=document.querySelector('.list [data-k="A"]')?.textContent
 const widths=[innerWidth,innerHeight,document.querySelector('#glass').getBoundingClientRect().height]
 if(val!=='次タブ'||full!=='A次のタブ')throw Error(val+full)
 for(let layer of [0,1,2,3,4,5,6,7,13,14]){
   for(let flags of layer===13?[0,16,24]:[0,8]){
    live({layer,flags,bindings:reference[layer],profile:1,action:0,app:'Preview'})
    if(document.querySelectorAll('.key').length!==([5,6].includes(layer)?21:42))throw Error(layer)
   }
 }
 return widths
 })()
 """){ result,error in print(result as Any,error as Any);exit(error == nil && window.isVisible && window.ignoresMouseEvents ? 0 : 5)}
}
DispatchQueue.main.asyncAfter(deadline:.now()+10){ exit(3) }
app.run()
