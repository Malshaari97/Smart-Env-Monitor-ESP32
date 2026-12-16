// Host tests run without Arduino libraries or hardware.
#include <assert.h>
#include <stdio.h>
#include "monitor.h"

int main() {
  using namespace env;
  Limits limits = {30, 70};
  assert(limits.valid());
  Limits bad = {NAN, 50};
  assert(!bad.valid());
  Sample s = {100, 24, 45};
  assert(classify(false, true, s, limits, 101) == Off);
  assert(classify(true, false, s, limits, 101) == Waiting);
  assert(classify(true, true, s, limits, 101) == Normal);
  assert(classify(true, true, s, limits, 6100) == Stale);
  assert(classify(true, true, {100,NAN,40}, limits, 101) == Fault);
  assert(classify(true, true, {100,24,101}, limits, 101) == Fault);
  assert(classify(true, true, {100,30,40}, limits, 101) == Hot);
  assert(classify(true, true, {100,20,70}, limits, 101) == Humid);
  assert(classify(true, true, {100,30,70}, limits, 101) == Both);
  s.ms = UINT32_MAX - 90;
  assert(classify(true, true, s, limits, 100) == Normal);
  assert(target(0,true)==20 && target(4095,true)==35);
  assert(target(0,false)==30 && target(4095,false)==80);
  assert(bars(NAN,true,true,20)==0);
  assert(bars(14,true,true,20)==1 && bars(15,true,true,20)==2);
  assert(bars(18,true,true,20)==3 && bars(22,true,true,20)==3);
  assert(bars(25,true,true,20)==4 && bars(26,true,true,20)==5);
  assert(bars(24,true,false,0)==2 && bars(70,false,false,0)==5);
  Button key;
  assert(!key.update(true, 10));
  assert(!key.update(false, 20));
  assert(!key.update(true, 36));
  assert(!key.update(true, 85));
  assert(key.update(true, 86));
  assert(!key.update(true, 200));
  assert(!key.update(false, 220));
  assert(!key.update(false, 270));
  assert(!key.update(true, UINT32_MAX - 20));
  assert(key.update(true, 30));
  History history;
  for (unsigned i=0; i<capacity+7; ++i) history.push({i,25,60});
  assert(history.size == capacity);
  for (unsigned i=0; i<capacity; ++i) assert(history.at(i).ms == i+7);
  puts("PASS: alerts, faults, timing, display, thresholds, buttons and ring buffer");
}
