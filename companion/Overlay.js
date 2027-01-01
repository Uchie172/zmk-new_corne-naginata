// The reference ties descriptions to known bindings, not to their current slots.
// Position 34 is the dial push, 6/19/20/21/35 the stick.
const positions=[0,1,2,3,4,5,13,14,15,16,17,18,28,29,30,31,32,33,42,43,44,
                 7,8,9,10,11,12,22,23,24,25,26,27,36,37,38,39,40,41,45,46,47]
const caps=left.concat(right)
function hid(code){
 if(!code||code===reference.none||code===reference.trans)return ''
 if(code&0x800000)return '特殊'
 const page=(code>>>16)&255,n=code&65535,m=code>>>24
 if(page===12)return ({226:'消音',233:'音量＋',234:'音量−',205:'再生'})[n]||'Media'
 if(page!==7)return '#'+n
 const name=n>=4&&n<=29?String.fromCharCode(61+n):n>=30&&n<=39?'1234567890'[n-30]:
 n>=58&&n<=69?'F'+(n-57):({40:'↵',41:'Esc',42:'⌫',43:'Tab',44:'空白',45:'-',46:'=',47:'[',48:']',49:'\\',51:';',52:"'",53:'`',54:',',55:'.',56:'/',76:'Del',79:'→',80:'←',81:'↓',82:'↑',224:'⌃',225:'⇧',226:'⌥',227:'⌘'})[n]||'#'+n
 return ['⌃','⇧','⌥','⌘'].filter((_,i)=>m&(1<<i)).join('')+name
}
// Keys follow the Sadie physical legends, including "-" for Naginata SEMI.
function editBoard(edit,app){
 const [pair,subtitle,color,labels]=editGuides[edit-1]
 const keys=edit<=2?'YUIOPHJKL-NM,./':'QWERTASDFGZXCVB'
 const map=Object.fromEntries([...keys].map((k,i)=>[k,labels[i]]))
 mode=0
 shift=false
 document.body.style.setProperty('--a',color)
 $('title').textContent='薙刀式　'+[...pair].join(' + ')
 $('sub').textContent=subtitle
 $('mark').innerHTML=svg(icons[1])
 $('chip').textContent=app
 $('body').replaceChildren(board(false,map),board(true,map))
 for(const el of $('body').querySelectorAll('.key')){
   if(pair.includes(el.dataset.k))el.classList.add('live','hot')
   const label=el.querySelector('i')
   if(label)label.classList.add('long')
 }
 for(const el of $('body').querySelectorAll('.screen'))el.textContent=pair
 $('foot').textContent=[...pair].join(' + ')+' を押したまま、'+(edit<=2?'右手':'左手')+'で操作　·　離すと終了'
}
function live(packet){
 if(packet.layer===1 && editGuides[packet.edit-1])return editBoard(packet.edit,packet.app)
 const {layer,flags,action,profile,bindings,app}=packet
 const opt=!!(flags&16)
 mode=opt?3:({0:0,1:1,2:2,3:4,4:5,5:6,6:7,7:8,13:0,14:2,19:0})[layer]??0
 shift=!!(flags&8)
 const legacy=reference['legacy'+layer]
 const oldNum=legacy && bindings[1]===legacy[1]
 const map={}, hints=[], stock=oldNum?legacy:reference[layer]||[], known=mapping(shift)
 if(oldNum)Object.assign(known,legacyNum(shift))
 const info=mode===6?browse:mode===7?media:null
 if(layer===19)Object.assign(known,{'⌥':'⌥','␣':'空白','-':'−',';':';','/':'/','=':'='})
 else if(mode===0)known.Del='⌫'
 if(mode===1){
    for(const key of 'QWERTASDFGZXCVBYUIOPHJKL-NM,./')delete known[key]
    Object.assign(known,naginataBase,{'"':'／',';':'!', '=':'?'})
 }
 if(layer===14&&(!shift||oldNum))Object.assign(known,{Q:'「',A:'（',Z:'『',F:'”'})
 for(const [i,pos] of positions.entries()){
    const id=bindings[pos],key=caps[i]
    if(id===reference.none||id===reference.trans)continue
    const src=stock[pos]===id?i:positions.findIndex(k=>stock[k]===id)
    const from=caps[src]
    let text=src<0?hid(id):known[from]
    if(opt){
        const letter=layer===1?from:hid(id)
        text=letter&&abc.includes(letter)?known[letter]:letter
    }
    if(text)map[key]=text
    if(info&&text&&from!=='⌥'&&src!==41)hints.push([key,info[from]||text])
 }
 $('body').replaceChildren(board(false,map))
 if(info){
    const list=document.createElement('div');list.className='list'
    for(const [key,text] of hints){
      const b=document.createElement('button'),k=document.createElement('kbd')
      b.dataset.k=key;k.textContent=key;b.append(k,text);list.append(b)
    }
    $('body').append(list)
    if(hints.length>12)list.style.cssText='grid-template-columns:repeat(3,1fr);gap:0;font-size:11px'
 }else $('body').append(board(true,map))
 document.body.style.setProperty('--a',mode===2&&shift?'#ff82af':colors[mode])
 $('title').textContent=(layer===19?'Universal Shift':layer===13&&!opt?'MOD':names[mode])+(shift?' + Shift':'')
 $('sub').textContent=layer===14?'薙刀式 · 数字と記号':layer===19?'薙刀式 · QWERTY':layer===13&&!opt?'修飾キー':titles[mode]
 $('mark').innerHTML=svg(icons[mode])
 $('chip').textContent=mode===8?'Bluetooth '+(profile+1):app
 const base=mode===0||mode===1||mode===3
 let turn=base?['音量','ページ移動','拡大・縮小','曲送り','AUTO'][action]||'ダイヤル':dial[mode]
 let click=base?'ミュート':press[mode]
 if(base&&action===4){
   const browser=['タブ切替','タブを閉じる']
   const pair=({1:['上下移動','クイックルック'],2:browser,7:browser,3:['音量','再生・停止'],4:['ブラシ径','取り消す'],5:['タブ切替','コマンドパレット'],6:['拡大・縮小','等倍']})[packet.smart]||['音量','ミュート']
   turn='AUTO · '+pair[0];click=pair[1]
 }
 const actions=[6,19,20,21,35].map(p=>hid(bindings[p]))
 const stick=actions.join('')==='↑←↵→↓'?'スティック　上下左右で移動・押すとEnter':
   actions.map((v,i)=>v?['上','左','押す','右','下'][i]+'：'+v:'').filter(Boolean).join('　')
 $('foot').innerHTML=svg('M3 12a9 9 0 1 1 9 9M3 6v6h6M12 8v4l3 2')+'<span>回転</span>'+turn+'　'+svg('M21 12a9 9 0 1 1-18 0 9 9 0 1 1 18 0M9 12h6M12 9v6')+'<span>押下</span>'+(bindings[34]!==stock[34]&&bindings[34]!==reference.peek[layer]?hid(bindings[34])||'—':click||'—')+'<strong class="push" id="detail"></strong>'
 const exit=caps[positions.findIndex(p=>bindings[p]===stock[0])]
 $('detail').textContent=info?(exit?exit+'  終了':''):mode===2?'':stick
}

function showStrip(small){
 document.body.classList.toggle('compact',small)
 if(!small)return
 let strip=$('strip')
 if(!strip){ strip=document.createElement('div');strip.id='strip';$('main').prepend(strip) }
 let title=document.createElement('b')
 title.textContent=$('title').textContent
 strip.replaceChildren(title)
 const focus=['','','UIOJ','QWER','NMJK','ESDF','ASFV','ASDF'][mode]||''
 for(const k of focus){
    const el=document.querySelector('.key[data-k="'+k+'"]')
    if(!el?.classList.contains('live'))continue
    const text=[2,3].includes(mode)?el.firstChild.textContent:el.querySelector('i')?.textContent
    if(!text)continue
    let span=document.createElement('span'),key=document.createElement('kbd')
    key.textContent=k;span.append(key,text);strip.append(span)
 }
}
