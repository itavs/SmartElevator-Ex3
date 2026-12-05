#include <Arduino.h>
#include <stdint.h>
#include <string.h>

// Supplemental static model only; independent of the production allocator.
struct Car { uint8_t floor; uint8_t unitsPerFloor; int8_t queued; };
// Explicit declaration avoids Arduino auto-prototype placement before Car.
static uint16_t score(const Car& c, uint8_t src, uint8_t dst);
static Car cars[2] = {{0, 1, -1}, {10, 2, -1}};
static char line[65];
static uint8_t used = 0;
static bool oversized = false;

static void resetState() {
  cars[0] = Car{0, 1, -1}; cars[1] = Car{10, 2, -1};
  digitalWrite(LED_BUILTIN, LOW);
}
static bool number(const char* s, uint16_t& value) {
  if (!*s) return false;
  value = 0;
  for (; *s; ++s) {
    if (*s < '0' || *s > '9') return false;
    const uint8_t digit = static_cast<uint8_t>(*s - '0');
    if (value > static_cast<uint16_t>((65535UL - digit) / 10UL)) return false;
    value = static_cast<uint16_t>(value * 10UL + digit);
  }
  return true;
}
static uint8_t distance(uint8_t a, uint8_t b) { return a > b ? a-b : b-a; }
static uint16_t score(const Car& c, uint8_t src, uint8_t dst) {
  uint16_t floors = distance(src, dst);
  uint16_t overhead = 0;
  if (c.queued >= 0) {
    floors += distance(c.floor, static_cast<uint8_t>(c.queued));
    floors += distance(static_cast<uint8_t>(c.queued), src);
    overhead = 4;
  } else floors += distance(c.floor, src);
  // At most 30 floors * 2 + 4 = 64 half-second units.
  return static_cast<uint16_t>(floors * c.unitsPerFloor + overhead);
}
static void timeValue(uint16_t units) {
  Serial.print(units/2); Serial.print('.'); Serial.print(units%2 ? '5' : '0');
}
static void state() {
  Serial.print(F("STATE a_floor=")); Serial.print(static_cast<unsigned>(cars[0].floor));
  Serial.print(F(" a_speed=2 a_queue="));
  if (cars[0].queued < 0) Serial.print(F("none")); else Serial.print(static_cast<unsigned>(cars[0].queued));
  Serial.print(F(" b_floor=")); Serial.print(static_cast<unsigned>(cars[1].floor));
  Serial.print(F(" b_speed=1 b_queue="));
  if (cars[1].queued < 0) Serial.print(F("none")); else Serial.print(static_cast<unsigned>(cars[1].queued));
  Serial.println();
}
static void handleLine() {
  for (uint8_t i=0; i<used; ++i) {
    const unsigned char ch = static_cast<unsigned char>(line[i]);
    if (ch != '\t' && (ch < 32 || ch > 126)) { Serial.println(F("ERROR code=CHARACTER")); return; }
  }
  char* tokens[5]; uint8_t count=0; char* cursor=line;
  while (*cursor) {
    while (*cursor==' ' || *cursor=='\t') ++cursor;
    if (!*cursor) break;
    if (count==5) { Serial.println(F("ERROR code=SYNTAX")); return; }
    tokens[count++]=cursor;
    while (*cursor && *cursor!=' ' && *cursor!='\t') ++cursor;
    if (*cursor) *cursor++='\0';
  }
  if (!count) { Serial.println(F("ERROR code=EMPTY")); return; }
  if (!strcmp(tokens[0],"RESET") && count==1) { resetState(); Serial.println(F("OK RESET")); return; }
  if (!strcmp(tokens[0],"STATE") && count==1) { state(); return; }
  const bool queue = !strcmp(tokens[0],"QUEUE");
  const bool clear = !strcmp(tokens[0],"CLEAR");
  if ((queue && count==3) || (clear && count==2)) {
    if (strlen(tokens[1])!=1 || (tokens[1][0]!='A' && tokens[1][0]!='B')) { Serial.println(F("ERROR code=ELEVATOR")); return; }
    const uint8_t car=static_cast<uint8_t>(tokens[1][0]-'A');
    uint16_t floor=0;
    if (queue && !number(tokens[2],floor)) { Serial.println(F("ERROR code=NUMBER")); return; }
    if (queue && floor>10) { Serial.println(F("ERROR code=RANGE")); return; }
    cars[car].queued=queue ? static_cast<int8_t>(floor) : -1;
    Serial.print(queue ? F("OK QUEUE elevator=") : F("OK CLEAR elevator=")); Serial.print(tokens[1][0]);
    if (queue) { Serial.print(F(" floor=")); Serial.print(floor); }
    Serial.println(); return;
  }
  if (!strcmp(tokens[0],"REQ") && count==4) {
    uint16_t id=0,src=0,dst=0;
    if (!number(tokens[1],id) || !number(tokens[2],src) || !number(tokens[3],dst)) { Serial.println(F("ERROR code=NUMBER")); return; }
    if (!id) { Serial.println(F("ERROR code=ID")); return; }
    if (src>10 || dst>10) { Serial.println(F("ERROR code=RANGE")); return; }
    const uint16_t a=score(cars[0],static_cast<uint8_t>(src),static_cast<uint8_t>(dst));
    const uint16_t b=score(cars[1],static_cast<uint8_t>(src),static_cast<uint8_t>(dst));
    const bool chooseA=a<=b;
    digitalWrite(LED_BUILTIN,chooseA ? HIGH : LOW);
    Serial.print(F("RESULT id=")); Serial.print(id);
    Serial.print(F(" elevator=")); Serial.print(chooseA ? 'A' : 'B');
    Serial.print(F(" etd_a=")); timeValue(a); Serial.print(F(" etd_b=")); timeValue(b); Serial.println(); return;
  }
  Serial.println(F("ERROR code=SYNTAX"));
}
void setup() {
  pinMode(LED_BUILTIN,OUTPUT); resetState(); Serial.begin(9600);
  Serial.println(F("READY uno-allocation-lab version=1 baud=9600"));
}
void loop() {
  while (Serial.available()>0) {
    const char ch=static_cast<char>(Serial.read());
    if (ch=='\n') {
      if (used && line[used-1]=='\r') --used;
      if (oversized || used>63) Serial.println(F("ERROR code=LINE_LONG"));
      else { line[used]='\0'; handleLine(); }
      used=0; oversized=false;
    } else if (!oversized) {
      if (used<64) line[used++]=ch; else oversized=true;
    }
  }
}
