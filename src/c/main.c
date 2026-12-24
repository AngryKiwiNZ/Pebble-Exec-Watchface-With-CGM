#include <pebble.h>

enum { MISSING, VALID, INVALID };
static Window *window;
static Layer *face;
static GFont large, value, body, small;
static GColor ink, accent, rule;
static int state, trend, count;
static time_t stamp;
static uint16_t seconds[36], glucose[36];

static int steps=-1, phone=-1, temperature=-100, condition;
static bool dark, health_available;
static AppTimer *light_timer;
static unsigned dark_samples;

static bool scheduled_night(int hour) {
  return hour>=22 || hour<7;
}

// Read the in-progress minute, which PebbleOS fills at query time. At
// second zero the partial record does not exist yet. Retry a second later.
static void sample_light(void *context) {
  light_timer=NULL;
  time_t now=time(NULL);
  bool was_dark=dark;
  int delay=30000;
  if (!health_available || scheduled_night(localtime(&now)->tm_hour)) {
    dark_samples=0;
    dark=false;
  } else {
    if (now%60==0) {
      delay=1000;
    } else {
      time_t start=now-now%60, end=now;
      HealthMinuteData sample;
      bool valid=health_service_get_minute_history(&sample,1,&start,&end)==1 &&
                 start==now-now%60 && !sample.is_invalid;
      if (valid && (sample.light==AmbientLightLevelDark ||
                    sample.light==AmbientLightLevelVeryDark)) {
        // Only the first dark reading needs a faster confirmation.
        if (dark_samples<2) dark_samples++;
        if (dark_samples==1) delay=10000;
      } else {
        dark_samples=0;
      }
      dark=dark_samples>=2;
    }
    light_timer=app_timer_register(delay,sample_light,NULL);
  }
  if (dark!=was_dark) layer_mark_dirty(face);
}

static void health(HealthEventType event,void *context) {
  health_available=health_service_metric_accessible(HealthMetricStepCount,
      time_start_of_today(),time(NULL)) & HealthServiceAccessibilityMaskAvailable;
  steps=health_available?health_service_sum_today(HealthMetricStepCount):-1;
  if (!light_timer) sample_light(NULL);
  layer_mark_dirty(face);
}

static void text(GContext *c, int x, int y, int w, const char *s, GFont font, GColor color) {
  graphics_context_set_text_color(c,color);
  graphics_draw_text(c,s,font,GRect(x,y,w,100),GTextOverflowModeWordWrap,GTextAlignmentCenter,NULL);
}

static void line(GContext *c,int x,int y,int a,int b) {
  graphics_draw_line(c,GPoint(x,y),GPoint(a,b));
}

static void arrow(GContext *c,int x,int dx,int dy) {
  int y = 122 + dy*6;
  x += dx*6;
  line(c,x-dx*12,y-dy*12,x,y);
  int k = dx && dy ? 3 : 5;
  line(c,x,y,x-k*(dx+dy),y-k*(dy-dx));
  line(c,x,y,x-k*(dx-dy),y-k*(dy+dx));
}

static void graph(GContext *c,int elapsed) {
  graphics_context_set_stroke_width(c,1);
  graphics_context_set_stroke_color(c,rule);
  line(c,34,205,226,205);
  for (int x=34;x<=226;x+=64)
    for (int y=174;y<=204;y+=6) line(c,x,y,x,y+1);
  text(c,32,204,28,"3h",small,accent);
  text(c,84,204,28,"2h",small,accent);
  text(c,148,204,28,"1h",small,accent);
  text(c,190,204,36,"now",small,accent);
  if (state!=VALID || elapsed<0 || elapsed>10800) return;
  int lo=45, hi=75;
  for (int i=0;i<count && elapsed+seconds[i]<=10800;i++) {
    if (glucose[i]<lo) lo=glucose[i];
    if (glucose[i]>hi) hi=glucose[i];
  }
  graphics_context_set_stroke_color(c,accent);
  graphics_context_set_fill_color(c,accent);
  graphics_context_set_stroke_width(c,2);
  GPoint prev=GPointZero;
  for (int i=0;i<count && elapsed+seconds[i]<=10800;i++) {
    GPoint p=GPoint(226-(elapsed+seconds[i])*192/10800,200-(glucose[i]-lo)*26/(hi-lo));
    if (i && seconds[i]-seconds[i-1]<=450) graphics_draw_line(c,prev,p);
    graphics_fill_circle(c,p,i?1:4);
    prev=p;
  }
}

static void footer(GContext *c) {
  char buf[16];
  graphics_context_set_stroke_color(c,accent);
  graphics_context_set_fill_color(c,accent);
  graphics_context_set_stroke_width(c,2);
  int x=69,y=233;
  if (condition==1) {
    graphics_fill_circle(c,GPoint(x,y),4);
    for (int i=0;i<8;i++) {
      int a=i*TRIG_MAX_ANGLE/8;
      int dx=cos_lookup(a),dy=sin_lookup(a);
      line(c,x+dx*6/TRIG_MAX_RATIO,y+dy*6/TRIG_MAX_RATIO,
           x+dx*8/TRIG_MAX_RATIO,y+dy*8/TRIG_MAX_RATIO);
    }
  } else if (condition>=2) {
    graphics_fill_circle(c,GPoint(x-5,y-1),4);
    graphics_fill_circle(c,GPoint(x,y-3),5);
    graphics_fill_circle(c,GPoint(x+5,y-1),4);
    for (int i=-1;i<=1;i++) {
      if (condition==3) line(c,x+5*i,y+5,x+5*i-1,y+7);
      if (condition==4) graphics_fill_circle(c,GPoint(x+5*i,y+6),1);
    }
  }
  if (temperature==-100) snprintf(buf,sizeof(buf),"--°C");
  else snprintf(buf,sizeof(buf),"%d°C",temperature);
  text(c,76,220,52,buf,body,ink);
  line(c,130,225,130,241);
  // Two small footprints.
  for (int i=0;i<2;i++) {
    int a=141+6*i,b=232-5*i;
    graphics_fill_circle(c,GPoint(a,b),2);
    line(c,a,b+1,a,b+3);
    graphics_fill_circle(c,GPoint(a,b+6),1);
  }
  if (steps<0) snprintf(buf,sizeof(buf),"--");
  else if (steps>=1000) snprintf(buf,sizeof(buf),"%d,%03d",steps/1000,steps%1000);
  else snprintf(buf,sizeof(buf),"%d",steps);
  text(c,150,220,58,buf,body,ink);
}

static void draw(Layer *layer,GContext *c) {
  graphics_context_set_fill_color(c,GColorBlack);
  graphics_fill_rect(c,layer_get_bounds(layer),0,GCornerNone);
  time_t now=time(NULL);
  struct tm *local=localtime(&now);
  bool night=dark || scheduled_night(local->tm_hour);
  ink=night?GColorRed:GColorWhite;
  accent=night?GColorRed:GColorFromRGB(85,255,170);
  rule=night?GColorDarkCandyAppleRed:GColorFromRGB(0,85,85);
  char buf[32];
  strftime(buf,sizeof(buf),"%a  %d %b",local);
  text(c,0,7,260,buf,body,accent);
  strftime(buf,sizeof(buf),"%H:%M",local);
  text(c,0,9,260,buf,large,ink);
  graphics_context_set_stroke_color(c,rule);
  line(c,25,100,99,100);
  line(c,161,100,235,100);
  line(c,166,111,166,159);
  text(c,0,90,260,"XDRIP",small,accent);
  int elapsed=state==VALID?(int)(now-stamp):0;
  graphics_context_set_stroke_color(c,accent);
  if (state==VALID && elapsed>=0) {
    bool fresh=elapsed<900;
    snprintf(buf,sizeof(buf),"%d.%d",glucose[0]/10,glucose[0]%10);
    // Use the same tenths of mmol/L as the displayed digits.
    int bg=glucose[0];
    GColor digits=(night || bg<40 || bg>140) ? GColorRed :
                  bg<=100 ? GColorGreen : GColorYellow;
    text(c,12,102,92,buf,value,digits);
    text(c,94,125,68,"mmol/L",body,ink);
    snprintf(buf,sizeof(buf),"%s%d min ago",fresh?"":"STALE  ",elapsed/60);
    text(c,6,148,158,buf,small,accent);
    if (fresh && trend) {
      graphics_context_set_stroke_width(c,3);
      if (trend==1 || trend==7) {
        arrow(c,123,0,trend==1?-1:1);
        arrow(c,134,0,trend==1?-1:1);
      } else arrow(c,128,trend>=3 && trend<=5,trend<4?-1:trend>4?1:0);
    }
  } else text(c,6,123,158,state==MISSING?"No reading":"Invalid reading",body,ink);
  graphics_context_set_stroke_width(c,2);
  graphics_draw_rect(c,GRect(179,116,11,11));
  line(c,182,113,187,113);
  line(c,182,130,187,130);
  graphics_draw_rect(c,GRect(179,140,11,16));
  line(c,182,143,187,143);
  snprintf(buf,sizeof(buf),"%d%%",battery_state_service_peek().charge_percent);
  text(c,193,108,50,buf,body,ink);
  if (!connection_service_peek_pebble_app_connection()) snprintf(buf,sizeof(buf),"OFF");
  else if (phone<0) snprintf(buf,sizeof(buf),"ON");
  else snprintf(buf,sizeof(buf),"%d%%",phone);
  text(c,193,135,50,buf,body,ink);
  graph(c,elapsed);
  footer(c);
}

static int number(DictionaryIterator *d,int key) {
  Tuple *t=dict_find(d,key);
  if (!t || (t->type!=TUPLE_UINT && t->type!=TUPLE_INT)) return -1;
  if (t->length==4) return t->value->int32;
  if (t->length==2) return t->value->uint16;
  return t->length==1?t->value->uint8:-1;
}

static void receive(DictionaryIterator *d,void *context) {
  if (dict_find(d,MESSAGE_KEY_Phone)) {
    phone=number(d,MESSAGE_KEY_Phone);
    if (phone>100) phone=-1;
  }
  if (dict_find(d,MESSAGE_KEY_Temperature)) {
    int v=number(d,MESSAGE_KEY_Temperature);
    temperature=v>=10 && v<=170?v-100:-100;
    condition=number(d,MESSAGE_KEY_Condition);
    if (temperature==-100 || condition<0 || condition>4) condition=0;
  }
  layer_mark_dirty(face);
  if (!dict_find(d,MESSAGE_KEY_State)) return;
  int next=number(d,MESSAGE_KEY_State);
  state=next==MISSING?MISSING:INVALID;
  if (next!=VALID) return;
  int ts=number(d,MESSAGE_KEY_Timestamp);
  trend=number(d,MESSAGE_KEY_Trend);
  Tuple *samples=dict_find(d,MESSAGE_KEY_Samples);
  if (ts<1000000000 || ts>time(NULL) || trend<0 || trend>7 ||
      !samples || samples->type!=TUPLE_BYTE_ARRAY || !samples->length ||
      samples->length>144 || samples->length%4) return;
  count=samples->length/4;
  for (int i=0;i<count;i++) {
    uint8_t *p=samples->value->data+4*i;
    seconds[i]=p[0]+256*p[1];
    glucose[i]=p[2]+256*p[3];
    if (seconds[i]>10800 || (i?seconds[i]<=seconds[i-1]:seconds[i]!=0) ||
        glucose[i]<11 || glucose[i]>333) return;
  }
  stamp=ts;
  state=VALID;
}

static void tick(struct tm *now,TimeUnits units) { health(HealthEventMovementUpdate,NULL); }
static void battery(BatteryChargeState charge) { layer_mark_dirty(face); }
static void connection(bool connected) {
  layer_mark_dirty(face);
  if (!connected) {
    phone=-1;
    temperature=-100;
    condition=0;
  }
  DictionaryIterator *d;
  if (connected && app_message_outbox_begin(&d)==APP_MSG_OK) {
    dict_write_uint8(d,MESSAGE_KEY_Sync,1);
    app_message_outbox_send();
  }
}

int main(void) {
  window=window_create();
  window_set_background_color(window,GColorBlack);
  face=window_get_root_layer(window);
  large=fonts_load_custom_font(resource_get_handle(RESOURCE_ID_TIME_82));
  value=fonts_load_custom_font(resource_get_handle(RESOURCE_ID_VALUE_44));
  body=fonts_load_custom_font(resource_get_handle(RESOURCE_ID_BODY_19));
  small=fonts_load_custom_font(resource_get_handle(RESOURCE_ID_SMALL_15));
  layer_set_update_proc(face,draw);
  app_message_register_inbox_received(receive);
  app_message_open(512,64);
  tick_timer_service_subscribe(MINUTE_UNIT,tick);
  battery_state_service_subscribe(battery);
  health_service_events_subscribe(health,NULL);
  health(HealthEventMovementUpdate,NULL);
  connection_service_subscribe((ConnectionHandlers){.pebble_app_connection_handler=connection});
  window_stack_push(window,true);
  connection(connection_service_peek_pebble_app_connection());
  app_event_loop();
  connection_service_unsubscribe();
  health_service_events_unsubscribe();
  if (light_timer) app_timer_cancel(light_timer);
  battery_state_service_unsubscribe();
  tick_timer_service_unsubscribe();
  app_message_deregister_callbacks();
  window_destroy(window);
  fonts_unload_custom_font(large);
  fonts_unload_custom_font(value);
  fonts_unload_custom_font(body);
  fonts_unload_custom_font(small);
}
