#pragma once

// Test images only (-DEMULATED). QEMU has no Wi-Fi, no ADC and no LED driver: the network goes
// through its emulated Ethernet card, the other two are replaced at link time.
namespace emulator {

void startNetwork();
bool online();

// Provokes the fault that scripts/emulate.py planted for this firmware slot, if any.
// `defaults`: the firmware ignored its stored settings.
void misbehave(bool defaults);

// What the light sensor reads from now on: 0 = bright, 4095 = dark.
void setSensor(int reading);

}  // namespace emulator
