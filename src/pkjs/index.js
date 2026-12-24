// PebbleKit JS. No persistent records or request logging.
var endpoint = 'http://127.0.0.1:17580/sgv.json?count=36';
var directions = ['None','DoubleUp','SingleUp','FortyFiveUp','Flat',
                  'FortyFiveDown','SingleDown','DoubleDown'];
var sent, busy, pendingSync, started;

function normalize(rows, now) {
  var invalid = {State: 2};
  if (!Array.isArray(rows)) return invalid;
  if (!rows.length) return {State: 0};
  var points = [], bytes = [];
  for (var i = 0; i < rows.length; i++) {
    var row = rows[i];
    if (!row || typeof row.date !== 'number' || !isFinite(row.date) ||
        row.date < 1000000000000 || row.date > now) return invalid;
    points.push(row);
  }
  points.sort(function(a,b) { return b.date - a.date; });
  var latest = Math.floor(points[0].date / 1000);
  var previous = -1;
  for (i = 0; i < points.length && bytes.length < 144; i++) {
    var offset = latest - Math.floor(points[i].date / 1000);
    if (offset > 10800 || offset === previous) continue;
    var value = points[i].sgv;
    if (typeof value !== 'number' || !isFinite(value) || value < 20 || value > 600) {
      if (!i) return invalid;
      continue;
    }
    previous = offset;
    var tenths = Math.round(value * 10 / 18);
    bytes.push(offset & 255, offset >> 8, tenths & 255, tenths >> 8);
  }
  return {State:1, Timestamp:latest, Trend:Math.max(0,directions.indexOf(points[0].direction)), Samples:bytes};
}

function poll(force) {
  if (busy) { if (force) pendingSync = true; return; }
  busy = true;
  function done() {
    busy = false;
    if (pendingSync) { pendingSync = false; poll(true); }
  }
  function deliver(message) {
    var signature = JSON.stringify(message);
    if (!force && signature === sent) return done();
    transmit(message, function() { sent = signature; done(); }, done);
  }
  var req = new XMLHttpRequest();
  req.onload = function() {
    if (req.status !== 200) return deliver({State:0});
    var message;
    try { message = normalize(JSON.parse(req.responseText), Date.now()); }
    catch (e) { message = {State:2}; }
    deliver(message);
  };
  req.onerror = req.ontimeout = function() { deliver({State:0}); };
  try {
    req.open('GET', endpoint, true);
    req.timeout = 15000;
    req.send();
  } catch (e) { deliver({State:0}); }
}

// Source subscriptions are independent from the local glucose request.
// Coalesce updates while Bluetooth is busy, giving CGM messages priority.
var status = {}, dirty = false, sending = false, waiting;
function transmit(message, ok, fail) {
  if (sending) { waiting = [message,ok,fail]; return; }
  sending = true;
  function finish(callback) {
    sending = false;
    callback();
    if (waiting) {
      var next = waiting;
      waiting = null;
      transmit.apply(null,next);
    } else if (dirty) flush();
  }
  try {
    Pebble.sendAppMessage(message,function(){finish(ok);},function(){finish(fail);});
  } catch (e) { finish(fail); }
}
function flush() {
  if (sending || !dirty) return;
  dirty = false;
  var packet = JSON.parse(JSON.stringify(status));
  transmit(packet,function(){},function(){
    // Retry on the next scheduled refresh, never in a tight loop.
    setTimeout(function(){dirty = true; flush();}, 60000);
  });
}
function update(fields) {
  Object.keys(fields).forEach(function(key) {
    if (status[key] !== fields[key]) {
      status[key] = fields[key];
      dirty = true;
    }
  });
  flush();
}
function subscribe(category,item,properties,parse,missing) {
  if (typeof Pebble.subscribeToSource !== 'function') return;
  function clear() { update(missing); }
  try {
    Pebble.subscribeToSource({
      category:category, item:item, properties:properties, limit:1,
      onError:clear,
      onData:function(e) {
        try {
          if (e.validUntilMs && e.validUntilMs <= Date.now()) return clear();
          update(parse(e.instances[0].properties));
        } catch (err) { clear(); }
      }
    });
  } catch (err) { clear(); }
}
function sources() {
  subscribe('phone','phone_state',['battery_level'],function(p){
    var level = p.battery_level.numericValue.value;
    if (typeof level !== 'number' || !(level >= 0 && level <= 100)) throw Error();
    return {Phone:Math.round(level)};
  },{Phone:255});
  subscribe('weather','location',['temperature','condition'],function(p){
    var t = p.temperature.numericValue;
    if (typeof t.value !== 'number' || !isFinite(t.value) || !/^°?[CF]$/.test(t.unit)) throw Error();
    var c = Math.round(/F$/.test(t.unit) ? (t.value-32)*5/9 : t.value);
    if (c < -90 || c > 70) throw Error();
    var desc = p.condition && p.condition.shortText && p.condition.shortText.text || '';
    var icon = /snow/i.test(desc)?4:/rain/i.test(desc)?3:/cloud/i.test(desc)?2:/sun/i.test(desc)?1:0;
    return {Temperature:c+100,Condition:icon};
  },{Temperature:255,Condition:0});
}

Pebble.addEventListener('ready', function() {
  started = true;
  poll(false);
  setInterval(function() { poll(false); }, 180000);
  sources();
});
Pebble.addEventListener('appmessage', function(event) {
  if (started && event.payload.Sync) {
    poll(true);
    if (Object.keys(status).length) { dirty = true; flush(); }
  }
});
