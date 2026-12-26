import React,{useState,useEffect} from 'react'
import {createRoot} from 'react-dom/client'
type Stats={keys:number,capacity:number,bytes:number,hits:number,misses:number,writes:number,expired:number,evicted:number,deletes:number,timers:number,clients:number,lastSave:number,dirty:number,saveError:number}
type Sample={t:number,reads:number,writes:number}
const fmt=(n:number)=>n.toLocaleString('en-US')
function App(){
 const [s,set]=useState<Stats>(),[online,connect]=useState(false),[samples,record]=useState<Sample[]>([]),[range,select]=useState(60)
 useEffect(()=>{
  let live=true,previous:Stats|undefined,last=0,timer:number
  async function refresh(){
   try{
    const res=await fetch('/stats',{cache:'no-store',signal:AbortSignal.timeout(3000)})
    const data:Stats=await res.json()
    if(!live)return
    const now=Date.now(),dt=(now-last)/1000
    if(previous){
     const reads=data.hits+data.misses-previous.hits-previous.misses,writes=data.writes+data.deletes-previous.writes-previous.deletes
     if(reads>=0&&writes>=0)record(a=>[...a.filter(v=>now-v.t<60000),{t:now,reads:reads/dt,writes:writes/dt}])
     else record([])
    }
    previous=data;last=now;set(data);connect(true)
   }catch{connect(false);previous=undefined;record([])}
   if(live)timer=window.setTimeout(refresh,1000)
  }
  refresh();return ()=>{live=false;clearTimeout(timer)}
 },[])
 const reads=s?s.hits+s.misses:0
 const a=samples.filter(v=>Date.now()-v.t<range*1000),peak=Math.max(1,...a.map(v=>Math.max(v.reads,v.writes)))
 const path=(k:'reads'|'writes')=>a.map(v=>(600-(a[a.length-1].t-v.t)*.6/range)+','+(172-160*v[k]/peak)).join(' ')
 return <><header><strong><svg width="32" height="32" viewBox="0 0 32 32"><path fill="#76e6bd" d="M1 9 16 1 31 9 16 17Z M1 16 5 14 16 20 27 14 31 16 16 24Z M1 23 5 21 16 27 27 21 31 23 16 31Z"/></svg>CacheCraft</strong><span className="status">{online?'● Connected':'○ Waiting for server'} · {location.host}</span></header>
 <h1>Cache overview</h1><p>{online?'Live activity · refreshes every second':'No connection. Any values below are from the last successful poll.'}</p>
 {s&&<><div className="metrics">{[['Stored keys',fmt(s.keys),fmt(s.capacity)+' key limit'],['Hit rate',reads?(100*s.hits/reads).toFixed(1)+'%':'—',fmt(reads)+' lookups'],['Payload',fmt(s.bytes)+' B','Keys + values'],['Clients',fmt(s.clients),'Other connections']].map(([k,v,n])=><section key={k}>{k}<div className="num">{v}</div><small>{n}</small></section>)}</div>
 <div className="split"><section><div className="row"><h2>Operations per second</h2><nav>{[15,30,60].map(n=><button key={n} className={range===n?'on':''} onClick={()=>select(n)}>{n}s</button>)}</nav></div>
 <div className="row"><small>Peak {peak===1&&a.every(v=>!v.reads&&!v.writes)?0:Math.max(0,...a.map(x=>Math.max(x.reads,x.writes))).toFixed(1)}</small><span className="legend">● Reads　<span style={{color:'#acb6ff'}}>● Writes + deletes</span></span></div>
 <svg className="plot" viewBox="0 0 600 180" preserveAspectRatio="none">{[12,52,92,132,172].map(y=><path key={y} d={'M0 '+y+'H600'} stroke="#354354"/>)}<polyline points={path('writes')} fill="none" stroke="#a7acff" strokeWidth="3"/><polyline points={path('reads')} fill="none" stroke="#76e6bd" strokeWidth="2"/></svg>
 <div className="row"><small>−{range}s</small><small>Now</small></div></section>
 <section><h2>Key capacity</h2><div className="num">{(100*s.keys/s.capacity).toFixed(1)}%</div><div className="track"><div style={{width:100*s.keys/s.capacity+'%'}}/></div>{[['Expiring keys',s.timers],['Expired',s.expired],['LRU evictions',s.evicted],['Deleted',s.deletes]].map(([k,v])=><div key={k} className="row line">{k}<code>{fmt(+v)}</code></div>)}</section></div>
 <div className="split"><section><h2>Session counters</h2>{[['Cache hits',s.hits],['Cache misses',s.misses],['Writes',s.writes]].map(([k,v])=><div key={k} className="row line">{k}<code>{fmt(+v)}</code></div>)}</section>
 <section><h2>Disk snapshot</h2><div className="num">{s.saveError?'Save failed':s.dirty?'Pending':'In sync'}</div><small>{s.lastSave?'Saved '+new Date(s.lastSave).toLocaleTimeString():'No save this session'}<br/>Automatic checkpoint every 5s</small></section></div></>}
 <footer><small>LOCAL MONITOR　/　Read only · Counters reset after restart</small></footer></>
}
createRoot(document.getElementById('app')!).render(<App/>)
