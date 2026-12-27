#pragma once

// Test images only (-DEMULATED). QEMU has no Wi-Fi, no ADC and no LED driver: the network goes
// through its emulated Ethernet card, the other two are replaced at link time.
namespace emulator {

void startNetwork();
bool online();

// Provokes the fault that scripts/emulate.py planted for this firmware slot, if any.
void misbehave();

}  // namespace emulator
