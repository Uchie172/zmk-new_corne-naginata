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
 for(let layer of [0,1,2,3,4,5,6,7,13,14,19]){
   for(let flags of layer===13?[0,16,24]:[0,8]){
    live({layer,flags,bindings:reference[layer],profile:1,action:0,app:'Preview'})
    const keys=[...document.querySelectorAll('.key')]
    if(layer===0){
      if([31,32,37,38].some(i=>keys[i].querySelector('i')))throw Error('base punctuation')
      if(!$('detail').textContent.includes('スティック'))throw Error('stick')
    }
    if(layer===3||layer===4){
      if(layer===3&&keys.find(k=>k.dataset.k==='C').classList.contains('live'))throw Error('FN C')
      const labels=layer===3?{'⇧':'メモ',Z:'輝度−',X:'輝度＋',V:'音声入力',B:'集中',N:'全画面スクショ',M:'範囲スクショ'}:
        {Y:'Full Screen',U:'Desktop',I:'Mission Control',H:'Stage Manager'}
      for(const [k,label] of Object.entries(labels)){
        const b=keys.find(b=>b.dataset.k===k)
        const value=b.querySelector('i').textContent.replace(String.fromCharCode(10),layer===3?'':' ')
        if(value!==label||b.scrollHeight>b.clientHeight+1||b.scrollWidth>b.clientWidth+1)throw Error(k+value)
      }
      if(layer===3&&keys.slice(-2).some(k=>k.classList.contains('live')))throw Error('FN thumbs')
    }
    if(layer===2||layer===14){
      if($('detail').textContent)throw Error('NUM footer')
      const enabled=keys.flatMap((k,i)=>k.classList.contains('live')?[i]:[])
      const expected=flags===8?[19,22,23,24,28,29,30,34,35,36,39]:
        [1,2,3,4,5,7,8,9,10,11,13,14,15,16,17,19,21,22,23,24,25,27,28,29,30,31,33,34,35,36,37,39,40,41]
      if(String(enabled)!==String(expected))throw Error('NUM '+layer+' '+flags+' '+enabled)
    }
    if(document.querySelectorAll('.key').length!==([5,6].includes(layer)?21:42))throw Error(layer)
   }
 }
 for(let edit=1;edit<=4;edit++){
   live({layer:1,edit,app:'Preview'})
   const pair=[...document.querySelectorAll('.key.hot')].map(e=>e.dataset.k).join('')
   const labels=document.querySelectorAll('.key.live i')
   if(pair!==['DF','CV','JK','M,'][edit-1]||labels.length!==(edit===3?14:15))throw Error('edit '+edit)
   if([...labels].some(l=>l.scrollWidth>l.parentElement.clientWidth))throw Error('width '+edit)
 }
 live({layer:1,flags:0,bindings:reference[1],profile:1,action:0,app:'Preview'})
 if(document.querySelector('.key.hot'))throw Error('release')
 for(const [key,label] of Object.entries({...naginataBase,'=':'?'})){
   const el=[...document.querySelectorAll('.key')].find(k=>k.dataset.k===key)
   if(!el.textContent.startsWith(label))throw Error('kana '+key+' '+el.textContent)
 }
 return widths
 })()
 """){ result,error in print(result as Any,error as Any);exit(error == nil && window.isVisible && window.ignoresMouseEvents ? 0 : 5)}
}
DispatchQueue.main.asyncAfter(deadline:.now()+10){ exit(3) }
app.run()
