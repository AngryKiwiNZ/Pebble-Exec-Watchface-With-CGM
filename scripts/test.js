// Runs the actual packaged entry point without a network connection.
const fs = require('fs'), vm = require('vm'), assert = require('assert');
const handlers = {}, delivered = [];
let poll, rows, reject = false, now = 1800000000000;
function XHR() {
  this.open = (method,url) => {
    assert.equal(method,'GET');
    assert.equal(url,'http://127.0.0.1:17580/sgv.json?count=36');
  };
  this.send = () => {
    if (rows === null) return this.onerror();
    this.responseText = JSON.stringify(rows);
    this.status = 200;
    this.onload();
  };
}
vm.runInNewContext(fs.readFileSync(process.argv[2] || 'build/pebble-js-app.js','utf8'),{
  Date:{now:()=>now}, XMLHttpRequest:XHR,
  setInterval(fn,ms) { assert.equal(ms,180000); poll=fn; },
  Pebble:{
    addEventListener(key,fn) { handlers[key]=fn; },
    sendAppMessage(msg,ok,fail) {
      if (reject) return fail();
      delivered.push(msg); ok();
    }
  }
});
function synthetic(age) {
  return Array.from({length:36},(_,i)=>({
    date:now-(age*60+i*300)*1000,sgv:106-Math.round(10*Math.sin(i/3)),direction:'FortyFiveUp'
  })).filter((_,i)=>i!==15 && i!==16);
}
rows=synthetic(2);
handlers.ready();
const fresh=delivered[0];
assert.equal(fresh.Timestamp,now/1000-120);
assert.equal(fresh.Trend,3);
assert.equal(fresh.Samples.length,136);
assert.equal(fresh.Samples[2],59);
assert.equal(Buffer.from(fresh.Samples).readUInt16LE(60),5100);
now+=180000; poll();
assert.equal(delivered.length,1);
handlers.appmessage({payload:{Sync:1}});
assert.equal(delivered.length,2);
rows=[]; reject=true; poll(); reject=false; poll();
assert.equal(delivered.length,3);
assert.equal(delivered[2].State,0);
rows=null; poll(); assert.equal(delivered.length,3);
rows=[{date:now,sgv:-1}]; poll(); assert.equal(delivered[3].State,2);
rows=[{date:now+1000,sgv:100}]; poll(); assert.equal(delivered.length,4);
rows=synthetic(22); poll(); assert.equal(delivered[4].Timestamp,now/1000-1320);
if (process.argv[3]) {
  now=Number(process.argv[3])*1000;
  for (const age of [2,22]) {
    rows=synthetic(age); poll();
    const m=delivered[delivered.length-1];
    console.log('--uint 1=1 2='+m.Timestamp+' 3='+m.Trend+' --bytes 4='+Buffer.from(m.Samples).toString('hex'));
  }
} else console.log('Companion checks passed');
