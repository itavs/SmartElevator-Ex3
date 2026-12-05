#include "../firmware/uno_allocation_lab/uno_allocation_lab.ino"
int main(int argc, char**) {
  setup();
  char ch;
  while (std::cin.get(ch)) { Serial.input.push_back(static_cast<unsigned char>(ch)); loop(); }
  if (argc > 1) std::cerr << hostLed; // Host-only LED-state test probe.
  return 0;
}
