#!/bin/sh
# Compile the production health callbacks on the host with a controlled clock/sensor.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -f "$work/test.c" "$work/test"; rmdir "$work"' EXIT
cat >"$work/test.c" <<'C'
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <time.h>
#include <stdio.h>
typedef int AppTimer;
typedef int HealthEventType;
typedef struct { int light; bool is_invalid; } HealthMinuteData;
enum { AmbientLightLevelVeryDark=1, AmbientLightLevelDark=2 };
static HealthMinuteData sample;
static int available_now=1, records=1, age=0, alarm, delay, hour=12, reads;
static void (*fire)(void *);
static time_t clock_now=1800000000;
#define time(p) clock_now
static struct tm local;
#define localtime(p) (local.tm_hour=hour,&local)
#define health_service_metric_accessible(a,b,c) available_now
#define HealthServiceAccessibilityMaskAvailable 1
#define health_service_sum_today(m) 129
#define layer_mark_dirty(f) ((void)0)
static int health_service_get_minute_history(HealthMinuteData *d,int n,time_t *s,time_t *e) {
  assert(n==1 && *s==clock_now-clock_now%60 && *e==clock_now);
  assert(clock_now%60);
  reads++;
  *s-=age;
  d[0]=sample;
  return records;
}
static AppTimer *app_timer_register(int ms,void (*cb)(void *),void *ctx) {
  assert((ms==1000 || ms==30000 || ms==10000) && !fire);
  delay=ms/1000;
  fire=cb;
  return &alarm;
}

C
sed -n '/^static int steps=/,/^static void text(/ { /^static void text(/!p; }' src/c/main.c >>"$work/test.c"
cat >>"$work/test.c" <<'C'
static void expire(void) {
  void (*cb)(void *)=fire;
  assert(cb);
  clock_now+=delay;
  fire=NULL;
  cb(NULL);
}
int main(void) {
  health(0,NULL);
  assert(fire && delay==1 && !reads && !dark && steps==129);
  sample.light=2;
  expire(); assert(!dark && reads==1 && delay==10);
  health(0,NULL); health(0,NULL); assert(reads==1);
  expire(); assert(dark && clock_now==1800000011 && delay==30);
  sample.light=3; expire(); assert(!dark);
  sample.light=1; expire(); assert(!dark && delay==10); sample.light=3; expire(); assert(!dark && delay==30);
  sample.light=2; expire(); expire(); assert(dark && delay==30); expire(); assert(dark && delay==30);
  sample.is_invalid=true; expire(); assert(!dark);
  sample.is_invalid=false; age=60; expire(); assert(!dark_samples);
  age=0; records=0; expire(); assert(!dark_samples);
  records=1; sample.light=0; expire(); assert(!dark_samples);
  hour=22; expire(); assert(!fire && scheduled_night(hour));
  hour=6; health(0,NULL); assert(!fire);
  hour=7; health(0,NULL); assert(fire && !scheduled_night(hour));
  available_now=0; health(0,NULL); expire(); assert(!fire && steps==-1);
  // Walk every possible phase relative to a minute tick.
  for(int phase=0;phase<60;phase++) {
    available_now=1; sample.light=4; clock_now=1800000000+phase;
    time_t start=clock_now;
    health(0,NULL); sample.light=2;
    while (!dark && clock_now-start<42) expire();
    assert(dark && clock_now-start>=10 && clock_now-start<=41);
    available_now=0; health(0,NULL); expire(); assert(!fire && !dark);
  }
  puts("Darkness timing checks passed for all 60 clock phases");
}

C
cc -std=c11 "$work/test.c" -o "$work/test"
"$work/test"
