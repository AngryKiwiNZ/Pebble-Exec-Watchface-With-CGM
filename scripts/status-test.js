// Synthetic subscription envelopes through the actual bundled entry point.
const vm=require('vm'), fs=require('fs'), assert=require('assert');
let events={}, feeds={}, sent=[], acks=[], retry;
function XHR() {
  this.open=()=>{};
  this.send=()=>this.onerror();
}
vm.runInNewContext(fs.readFileSync('build/pebble-js-app.js','utf8'),{
  XMLHttpRequest:XHR,setInterval(){},setTimeout(fn){retry=fn;},
  Pebble:{
    addEventListener(key,fn){events[key]=fn;},
    subscribeToSource(c){feeds[c.category+'/'+c.item]=c;},
    sendAppMessage(m,ok,fail){sent.push(m);acks.push({ok,fail});}
  }
});
events.ready();
const phone=feeds['phone/phone_state'], weather=feeds['weather/location'];
function emit(feed,properties){feed.onData({instances:[{properties}]});}
function charge(value){emit(phone,{battery_level:{numericValue:{value}}});}
function forecast(value,unit,text) {
  emit(weather,{temperature:{numericValue:{value,unit}},condition:{shortText:{text}}});
}
charge(72);
forecast(18,'°C','Partly cloudy');
assert.equal(sent.length,1);
acks.shift().ok();
function check(i,p,t,c) {
  assert.deepStrictEqual(JSON.parse(JSON.stringify(sent[i])),{Phone:p,Temperature:t,Condition:c});
}
check(1,72,118,2);
acks.shift().ok();
charge(72);
assert.equal(sent.length,2);
forecast(23,'°F','Light snow');
check(2,72,95,4);
acks.shift().fail(); retry();
check(3,72,95,4); acks.shift().ok();
charge(0); check(4,0,95,4); acks.shift().ok();
weather.onError(); check(5,0,255,0); acks.shift().ok();
phone.onError(); check(6,255,255,0); acks.shift().ok();
charge(100); acks.shift().ok();
forecast(-12,'°C','Heavy rain'); check(8,100,88,3); acks.shift().ok();
forecast(22,'°C','Sunny'); check(9,100,122,1);
if (process.argv[2]) {
  const packet=sent[Number(process.argv[2])];
  console.log('6='+packet.Phone+' 7='+packet.Temperature+' 8='+packet.Condition);
} else console.log('Phone and weather subscriptions passed');
