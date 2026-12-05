#pragma once
// Host-only sketch shim, not AVR/hardware evidence.
#include <iostream>
#include <deque>
#define F(x) x
#define LED_BUILTIN 13
#define LOW 0
#define HIGH 1
#define OUTPUT 1
static int hostLed = LOW;
inline void pinMode(int, int) {}
inline void digitalWrite(int, int value) { hostLed = value; }
struct HostSerial {
  std::deque<unsigned char> input;
  void begin(unsigned) {}
  int available() const { return static_cast<int>(input.size()); }
  int read() { auto x=input.front(); input.pop_front(); return x; }
  template<class T> void print(T value) { std::cout << value; }
  template<class T> void println(T value) { print(value); println(); }
  void println() { std::cout << '\n'; }
};
static HostSerial Serial;
