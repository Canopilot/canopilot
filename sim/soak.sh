#!/usr/bin/env bash
# Windows host soak; only child PIDs are terminated. Artifacts: .build/soak-*/.
# Usage: bash sim/soak.sh [--days 7] [--speed N] [--probe-only] [--port 41100]
set -euo pipefail
cd "$(dirname "$0")/.."
bash sim/build.sh
exec node - "$@" <<'JS'
const fs=require('fs'),path=require('path'),cp=require('child_process'),net=require('net');
const args=process.argv.slice(2),option=(n,d)=>args.includes(n)?Number(args[args.indexOf(n)+1]):d;
const days=option('--days',7),port=option('--port',41100),speed=option('--speed',200);
if(process.platform!=='win32'||!Number.isInteger(days)||days<7||!Number.isInteger(port)||port<41000||port>41995||!Number.isInteger(speed)||speed<=0)throw Error('requires Windows, days >=7, port 41000..41995, speed >0');
const root=process.cwd(),out=path.join(root,'.build','soak-'+new Date().toISOString().replace(/[:.]/g,'-'));
fs.mkdirSync(out,{recursive:true});
const say=s=>{console.log(s);fs.appendFileSync(path.join(out,'output.log'),s+'\n');};say('ARTIFACTS='+out);
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
async function http(url,data,raw=false){const r=await fetch(url,{method:data===undefined?'GET':'POST',body:data===undefined?undefined:JSON.stringify(data),headers:{'Content-Type':'application/json'},signal:AbortSignal.timeout(3000)});const t=await r.text();if(!r.ok)throw Error('HTTP '+r.status+' '+url+' '+t);return raw?t:JSON.parse(t);}
async function free(p){await new Promise((resolve,reject)=>{const s=net.createServer();s.once('error',reject);s.listen(p,'127.0.0.1',()=>s.close(resolve));});}
function resources(pid){return JSON.parse(cp.execFileSync('powershell.exe',['-NoProfile','-NonInteractive','-Command',`$p=Get-Process -Id ${pid} -ErrorAction Stop; [pscustomobject]@{private=$p.PrivateMemorySize64;working_set=$p.WorkingSet64;handles=$p.HandleCount} | ConvertTo-Json -Compress`],{encoding:'utf8',windowsHide:true}).trim());}
const children=new Set();
async function stop(c){if(c.exitCode===null){c.kill();await Promise.race([new Promise(r=>c.once('exit',r)),sleep(5000)]);}children.delete(c);say(`STOP owned_pid=${c.pid} exit=${c.exitCode} signal=${c.signalCode}`);}
for(const signal of ['SIGINT','SIGTERM'])process.on(signal,()=>{for(const c of children)c.kill();process.exit(130);});
class Room{
 constructor(speed,label){Object.assign(this,{speed,label,dir:path.join(out,label),children:[],url:`http://127.0.0.1:${port}`});}
 start(name,args){const fd=fs.openSync(path.join(this.dir,name+'.log'),'w');const c=cp.spawn(path.join(root,'.build','sim',name+'.exe'),args,{stdio:['ignore',fd,fd],windowsHide:true});fs.closeSync(fd);this.children.push(c);children.add(c);c.on('error',e=>this.spawnError=e);return c;}
 get(p){return http(this.url+'/cp/api/'+p);}
 async post(p,d){const r=await http(this.url+'/cp/api/'+p,d);if(r.ok!==true)throw Error(p+' '+JSON.stringify(r));return r;}
 fake(i,entity,value){return http(`http://127.0.0.1:${port+i}/sim/set?`+new URLSearchParams({entity,value}),{},true);}
 node(i){return http(`http://127.0.0.1:${port+i}/sim/state`);}
 async wait(fn,seconds=10){const until=Date.now()+seconds*1000;let err;while(Date.now()<until){if(this.spawnError)throw this.spawnError;if(this.children.some(c=>c.exitCode!==null))throw Error('owned child exited');try{const v=await fn();if(v)return v;}catch(e){err=e;}await sleep(10);}throw Error('condition deadline'+(err?': '+err.message:''));}
 async close(){for(const c of [...this.children].reverse())await stop(c);}
 async init(){fs.mkdirSync(path.join(this.dir,'data'),{recursive:true});fs.writeFileSync(path.join(this.dir,'settings.json'),'{}\n');for(let i=0;i<5;i++)await free(port+i);try{
  this.start('cp_fake_devices',['--bind','127.0.0.1','--speed',String(this.speed),'--esphome',`clima1:${port+1}:clima-co2`,'--esphome',`clima2:${port+2}:clima`,'--esphome',`potencia:${port+3}:potencia`,'--esphome',`riego:${port+4}:riego`]);
  this.master=this.start('cp_master_host',['--bind','127.0.0.1','--port',String(port),'--speed',String(this.speed),'--state',this.dir,'--data',path.join(this.dir,'data')]);await this.wait(async()=>(await this.get('ping')).ok);
  for(const [i,id]of ['clima1','clima2','potencia','riego'].entries())await this.post('devices/add',{driver:'esphome',host:'127.0.0.1',port:port+i+1,id});await sleep(300);
  for(const id of ['clima2'])await this.post('devices/confirm',{id,kind:'clima',links:[{entity:'sensor/Temperatura clima_sht4x_44',key:id+'/clima/temp'},{entity:'sensor/Humedad clima_sht4x_44',key:id+'/clima/rh'}]});
  await this.post('devices/confirm',{id:'clima1',kind:'clima',links:[{entity:'sensor/Temperatura clima_sht4x_44',key:'clima1/clima/temp'},{entity:'sensor/Humedad clima_sht4x_44',key:'clima1/clima/rh'},{entity:'sensor/CO2 clima_scd4x_62',key:'clima1/scd4x_62/co2'}]});  // la válvula pide un sensor de CO2
  await this.post('devices/confirm',{id:'potencia',kind:'potencia',links:[{entity:'switch/Salida 1',key:'potencia/deshumidificador',role:'deshumidificador'},{entity:'switch/Valvula CO2',key:'potencia/co2',role:'co2_valvula'},{entity:'light/Luces dim',key:'potencia/luz',role:'luz'},{entity:'climate/Aire',key:'potencia/aire',role:'aire'}]});
  await this.post('devices/confirm',{id:'riego',kind:'riego',links:[{entity:'switch/Bomba',key:'riego/bomba',role:'bomba'},{entity:'switch/Zona 1',key:'riego/zona1',role:'zona1'},{entity:'binary_sensor/Flujo',key:'riego/flujo',role:'flujo'}]});
  // Confirmar reabre el stream de cada equipo: mientras llega su inventario, sus salidas no están disponibles y un POST rules o controllers las rechaza.
  await sleep(300);await this.wait(async()=>(await this.get('devices')).devices.every(d=>d.inventory.known&&!d.inventory.collecting));
  await this.post('devices/setting',{device:'riego',entity:'number/Zona max abierta',value:900});  // la zona nace con 120 s de tope; el ensayo riega hasta 5 min
  await this.post('virtuals',{virtuals:[{id:'clima',op:'average',points:['clima1/clima','clima2/clima']}]});const phases=await this.get('phases');for(const ph of phases.phases){ph.day={temp:25,rh:60};ph.night={temp:21,rh:60};}await this.post('phases',phases);
  await this.post('controllers',{controllers:[{id:'hr',variable:'rh',source:{op:'single',points:['clima']},targets:['vege','flora','secado'].map(phase=>({phase,day:60,night:60})),band:5,outputs:[{role:'deshumidificador',direction:'lowers'}]}]});
  await this.wait(()=>this.post('rules',{rules:[{id:'soak-aviso',when:{kind:'every',minutes:1},do:[{kind:'notify',text:'soak anti-repeat'}]},{id:'soak-conflict',when:{kind:'every',minutes:3},do:[{kind:'switch',output:'potencia/deshumidificador',on:true,minutes:0}]}]}),30);  // la salida cuenta recién con el inventario del equipo cargado: bajo carga tarda más que el sleep
  await this.fake(4,'binary_sensor/Flujo',1);await this.wait(()=>this.post('devices/setting',{device:'riego',entity:'number/Zona max abierta',value:900}),30);  // el primer ejercicio riega 5 min y el master le pone 120 s al equipo nuevo: se sube por el master, como en Riego › Cambiar máximo (escrito directo en el simulado, el master se queda con el menor mientras su escritura de 120 s esté en vuelo)
  await this.wait(async()=>(await this.get('state')).sensors.some(s=>s.key==='clima/rh'&&s.value!==null));say(`START label=${this.label} speed=${this.speed} master_pid=${this.master.pid} devices_pid=${this.children[0].pid} ports=${port}-${port+4}`);return this;
 }catch(e){await this.close();throw e;}}
}
const outputs=s=>Object.fromEntries(s.outputs.map(o=>[o.key,o]));
async function exercise(r,minutes=1){
minutes=Math.max(minutes,Math.ceil(3*r.speed/60));  // >= 3 s reales regando: 1 min a velocidad 200 son 0,3 s y un sondeo lento (CPU cargada) no llega a ver la bomba prendida
const errors=[],witness={minutes,speed:r.speed};let step='irrigation start';const started=Date.now();try {
 const existing=await r.get('state'); if(existing.irrigation.running)throw Error('irrigation still blocked in '+existing.irrigation.stage);
 for(const t=Date.now();;){try{await r.post('irrigate',{zone:1,seconds:minutes*60});break;}catch(e){if(!/supera el máximo/.test(e.message)||Date.now()-t>30000)throw e;await sleep(200);}}  // el máximo de 900 s del simulado le llega al master con el próximo sondeo
 step='irrigation observed ON';await r.wait(async()=>{const s=await r.get('state'),o=outputs(s);return s.irrigation.stage==='pumping'&&o['riego/bomba'].observed===true&&o['riego/zona1'].observed===true;},Math.max(5,900/r.speed));
 witness.irrigation_node=await r.node(4);if(witness.irrigation_node.mode!=='normal')throw Error('irrigation node entered backup');
 step='irrigation completion';let earlyCut=false; await r.wait(async()=>{const s=await r.get('state'),o=outputs(s); if(s.irrigation.stage==='pumping' && s.irrigation.remaining_s<minutes*60-10 && s.irrigation.remaining_s>2 && o['riego/bomba'].on===false)earlyCut=true; return !s.irrigation.running;},Math.max(5,(minutes*60+1200)/r.speed));
 await r.wait(async()=>{const o=outputs(await r.get('state'));return ['riego/bomba','riego/zona1'].every(k=>o[k].observed===false);},5);
 // El CSV registra cada orden: detecta un corte incluso si cae entre dos muestras HTTP.
 step='irrigation duration';const ended=await r.get('state'),dates=[...new Set([existing.time.local.slice(0,10),ended.time.local.slice(0,10)])];let records=[];
 for(const date of dates)records.push(...rows(await http(r.url+'/cp/api/export?date='+date,undefined,true)).slice(1));
 const actions=records.filter(x=>x[2]==='action'&&x[3]==='riego/bomba');let start=-1;
 for(let i=0;i<actions.length;i++)if(actions[i][4]==='on'&&actions[i][5]==='riego:zona1 manual')start=i;
 const cut=actions.slice(start+1).find(x=>x[4]==='off');if(start<0||!cut)throw Error('missing pump duration witness');
 const elapsed=(new Date(cut[0].replace(' ','T'))-new Date(actions[start][0].replace(' ','T')))/1000;
 witness.pump={on:actions[start],off:cut,elapsed_s:elapsed,requested_s:minutes*60};if(elapsed<minutes*60)throw Error(`pump duration ${elapsed}s < ${minutes*60}s, cut by «${cut[5]}» at ${cut[0]}`);  // «bomba sin válvula abierta» = la válvula quedó sin observar 180 s: a velocidad 200 son 0,9 s reales
 if(earlyCut)throw Error('irrigation pump cut before requested duration (stale valve observation)');
 } catch(e) { const s=await r.get('state'); errors.push({invariant:'irrigation',message:step+': '+e.message+' state='+JSON.stringify({irrigation:s.irrigation,outputs:s.outputs.filter(o=>o.key.startsWith('riego/'))})}); }
 try { step='manual observed ON';const mm=Math.max(2,Math.ceil(5*r.speed/60));let visto='nunca manual';  // que el manual dure >= 5 s reales: con 2 min a velocidad 200 (0,6 s) un sondeo lento bajo carga no llega a verlo
 await r.post('manual',{output:'potencia/deshumidificador',on:true,minutes:mm});await r.wait(async()=>{const s=await r.get('state'),o=outputs(s)['potencia/deshumidificador'];if(o.manual)visto=`manual on=${o.on} observed=${o.observed} owner=${o.owner}`;if(o.manual&&o.owner==='manual'&&o.on&&o.observed===true){witness.manual_on={epoch:s.time.epoch,output:o};return true;}return false;},mm*60/r.speed).catch(e=>{throw Error(e.message+' (visto: '+visto+')');});

 step='manual expiry';await r.wait(async()=>{const o=outputs(await r.get('state'))['potencia/deshumidificador'];return !o.manual&&o.owner==='controlador'&&!o.on;},mm*60/r.speed+5);
 step='manual observed OFF';await r.wait(async()=>outputs(await r.get('state'))['potencia/deshumidificador'].observed===false,5);
 witness.manual_off=await r.get('state');witness.manual_node=await r.node(3);if(witness.manual_node.mode!=='normal')throw Error('manual node entered backup');
 } catch(e) { const s=await r.get('state'); errors.push({invariant:'manual_expiry',message:step+': '+e.message+' output='+JSON.stringify(outputs(s)['potencia/deshumidificador'])}); }
 fs.appendFileSync(path.join(out,'exercises.jsonl'),JSON.stringify({...witness,wall_ms:Date.now()-started,errors})+'\n');return errors;
}
// This fixture has no embedded commas/newlines in the inspected CSV fields.
const rows=t=>t.trim().split(/\r?\n/).map(x=>x.split(','));
const localDate=d=>`${d.getFullYear()}-${String(d.getMonth()+1).padStart(2,'0')}-${String(d.getDate()).padStart(2,'0')}`;
const nextDate=d=>{const v=new Date(d+'T12:00:00');v.setDate(v.getDate()+1);return localDate(v);};
async function main(){
 say(`SPEED=${speed}`);if(args.includes('--probe-only')){const r=await new Room(speed,'probe').init();try{const errors=await exercise(r,5);if(errors.length)throw Error(JSON.stringify(errors));say('PROBE OK');}finally{await r.close();}return;}
 const names=['master','lights','ownership','irrigation','alerts','midnight','history_storage','memory_handles','manual_expiry'];const failures={},counts=Object.fromEntries(names.map(n=>[n,0]));let day=1,current={},hours=0,r;
 function check(name,ok,detail){counts[name]++;if(!ok&&!failures[name]){failures[name]={day,detail};say(`FALLA invariant=${name} day=${day} ${detail}`);fs.writeFileSync(path.join(out,'failure-'+name+'.json'),JSON.stringify({day,detail,state:current},null,2));}}
 const samples=[],seenNotices=new Set(),seenPhases=new Set();let lastNotice=null;
 try{r=await new Room(speed,'run').init();const base=(await r.get('state')).time.epoch,origin=localDate(new Date(base*1000));let scheduledDate=nextDate(origin),expected='flora',previousPhase='vege',lastSize=0;await r.post('phases',{automatic:true});await r.post('phases/schedule',{name:expected,on:scheduledDate,at:'00:00'});
  for(let hour=1;hour<=days*24;hour++){
   current=await r.wait(async()=>{const s=await r.get('state');return s.time.epoch>=base+hour*3600?s:false;},Math.max(10,7200/speed));const epoch=current.time.epoch;day=Math.floor((epoch-base)/86400)+1;
   check('master',(await r.get('ping')).ok===true&&epoch<base+(hour+1)*3600,`ping and no skipped hourly sample hour=${hour} lateness_s=${epoch-base-hour*3600} window_s=3600`);const date=current.time.local.slice(0,10),[h,m]=current.time.local.slice(11).split(':').map(Number),minute=h*60+m;
   check('midnight',current.phase===(date<scheduledDate?previousPhase:expected),`phase=${current.phase} date=${date} scheduled=${scheduledDate} expected=${expected}`);
   const lightOn=(minute-360+1440)%1440<(current.phase==='vege'?1080:current.phase==='flora'?720:0),o=outputs(current);
   check('lights',current.light.state===(lightOn?'on':'off')&&o['potencia/luz'].on===lightOn,JSON.stringify({local:current.time.local,light:current.light,output:o['potencia/luz']}));
   check('ownership',o['potencia/deshumidificador'].owner==='controlador'&&o['potencia/deshumidificador'].on===false,JSON.stringify(o['potencia/deshumidificador']));const mismatches=Object.values(o).filter(x=>x.owner&&x.observed!==null&&x.on!==x.observed&&x.since_s>180);check('ownership',!mismatches.length,'persistent commanded/observed mismatch '+JSON.stringify(mismatches));
   check('manual_expiry',!Object.values(o).some(x=>x.manual),'manual still present at hourly sample');check('irrigation',!current.irrigation.running&&!o['riego/bomba'].on&&!o['riego/zona1'].on,JSON.stringify(current.irrigation));
   const csv=await http(r.url+'/cp/api/export?date='+date,undefined,true),records=rows(csv);const notices=records.filter(x=>x[2]==='event'&&x[3].startsWith('aviso')&&x[5]==='regla:soak-aviso'&&!x[4].endsWith('(silenciado)')).map(x=>x[0]);await r.get('alerts');
   for(const stamp of [...new Set(notices)].sort())if(!seenNotices.has(stamp)){const when=new Date(stamp.replace(' ','T')).getTime()/1000;check('alerts',lastNotice===null||when-lastNotice>=600,`notice=${stamp} previous_epoch=${lastNotice} interval=${lastNotice===null?'-':when-lastNotice}`);lastNotice=when;seenNotices.add(stamp);}check('alerts',notices.length>0||minute<12,'no notification witness in daily CSV');  // pasada la medianoche el primero sin silenciar llega hasta 10 min + 1 después del último de ayer
   for(const row of records.filter(x=>x[2]==='event'&&x[3]==='fase'&&x[5]==='programada'))if(!seenPhases.has(row[0])){seenPhases.add(row[0]);check('midnight',row[0].slice(11,16)==='00:00','transition CSV '+JSON.stringify(row));}
   const dataDir=path.join(r.dir,'data'),size=fs.readdirSync(dataDir).filter(f=>f.endsWith('.csv')).reduce((n,f)=>n+fs.statSync(path.join(dataDir,f)).size,0),hist=await r.get('history?hours=6&keys=clima/rh');
   check('history_storage',current.storage.ok&&size>lastSize&&records.length>1&&hist.series?.['clima/rh']?.length>0,`bytes=${size} previous=${lastSize} storage=${JSON.stringify(current.storage)} history=${JSON.stringify(hist).slice(0,250)}`);lastSize=size;
   const res=resources(r.master.pid);samples.push(res);const baseline=samples[23];check('memory_handles',samples.length<=24||(res.private<=baseline.private+16*1024*1024&&res.handles<=baseline.handles+32),`Windows current=${JSON.stringify(res)} warmup_hour24=${JSON.stringify(baseline)}`);
   fs.appendFileSync(path.join(out,'samples.jsonl'),JSON.stringify({hour,epoch,lateness_s:epoch-base-hour*3600,state:current,windows:res,csv_bytes:size})+'\n');
   const errors=await exercise(r,hour===1?5:1);current=await r.get('state');for(const name of ['irrigation','manual_expiry']){const e=errors.find(e=>e.invariant===name);check(name,!e,e?'exercise '+e.message:'network-confirmed cycle');}if(errors.some(e=>e.invariant==='irrigation'))await r.post('irrigate/stop',{});
   hours=hour;if(hour%24===0){say(`DAY completed=${hour/24} hours=${hour} elapsed_sim_s=${epoch-base} phase=${current.phase} csv_bytes=${size} windows=${JSON.stringify(res)} failures=${Object.keys(failures).length}`);previousPhase=expected;expected=expected==='flora'?'vege':'flora';scheduledDate=nextDate(date);await r.post('phases/schedule',{name:expected,on:scheduledDate,at:'00:00'});}
  }
  check('midnight',seenPhases.size>=7,'CSV midnight transitions='+seenPhases.size);say(`COMPLETE simulated_hours=${hours} simulated_days=${hours/24} hourly_samples=${samples.length} notification_witnesses=${seenNotices.size} midnight_transitions=${seenPhases.size}`);
 }catch(e){say('ABORT '+e.stack);for(const n of names)check(n,false,'incomplete verification: '+e.message);}
 finally{if(r)await r.close();for(const n of names)say(`INVARIANT ${n} ${failures[n]?'FALLA':'OK'} first_failure_day=${failures[n]?.day??'-'} checks=${counts[n]}`);fs.writeFileSync(path.join(out,'result.json'),JSON.stringify({speed,hours,failures,checks:counts},null,2));}
 process.exitCode=Object.keys(failures).length?1:0;
}
main().catch(async e=>{say('FATAL '+e.stack);for(const c of [...children])await stop(c);process.exitCode=1;});
JS
