// Prediction: warm boot adopts the hardware registers without any OUTPUT/CONFIG writes.
// Cold boot prepares OUTPUT=0 while all channels are still inputs.
#include "pca9554.h"
#include <cstdio>
using esphome::pca9554::PCA9554Component;
static int checks = 0, fails = 0;
static void check(bool ok, const char *name) {
  ++checks;
  if (!ok) { ++fails; std::printf("FAIL %s\n", name); }
}
int main() {
  for (uint8_t config : {uint8_t(0x00), uint8_t(0xf0), uint8_t(0xff)}) {
    PCA9554Component chip;
    chip.registers[1] = 0x0f;
    chip.registers[3] = config;
    chip.setup();
    if (config != 0xff) {
      check(chip.registers[1] == 0x0f, "warm OUTPUT adopted");
      check(chip.registers[3] == config, "warm CONFIG adopted");
      check(chip.writes.empty(), "warm setup does not write registers");
      // The following valve/deshumidificador GPIO setup must preserve the lamps, CH1-CH4.
      chip.digital_write(6, false);
      chip.pin_mode(6, esphome::gpio::FLAG_OUTPUT);
      check((chip.registers[1] & 0x0f) == 0x0f, "other output setup preserves lamps");
    } else {
      check(chip.registers[1] == 0, "cold OUTPUT low");
      check(chip.registers[3] == 0xff, "cold channels remain inputs until configured");
      chip.pin_mode(0, esphome::gpio::FLAG_OUTPUT);
      check(chip.registers[1] == 0 && chip.registers[3] == 0xfe, "cold first lamp stays off");
    }
  }
  // INPUT says nothing about the relays: a glitch reading it must not lock their OFF out.
  {
    PCA9554Component chip;
    chip.registers[1] = 0x01;
    chip.registers[3] = 0;
    chip.fail_read_reg = 0;
    chip.fail_read_count = 1;
    chip.setup();
    check(!chip.is_failed() && chip.writes.empty(), "one INPUT glitch at boot is not fatal");
    check(chip.write_output_mask(0x01, 0) && chip.registers[1] == 0, "relay left on accepts OFF after an INPUT glitch");
  }
  // Unknown state is never mistaken for cold boot: nothing is written, every write says so, and it keeps
  // retrying (once per second) until CONFIG and OUTPUT can be read.
  for (int reg : {1, 3}) {
    PCA9554Component chip;
    chip.registers[1] = 0x1e;
    chip.registers[3] = 0;
    chip.fail_read_reg = reg;
    chip.setup();
    check(!chip.is_failed() && chip.writes.empty(), "unreadable state at boot writes nothing");
    check(chip.reads[reg] == 3, "boot read failure has bounded attempts");
    for (int i = 0; i < 50; ++i) {
      esphome::fake_ms += 100;
      check(!chip.write_output_mask(0x02, 0), "unknown state: OFF is not confirmed");
      chip.pin_mode(1, esphome::gpio::FLAG_OUTPUT);
    }
    check(chip.writes.empty(), "unknown state: no write reaches the chip");
    check(chip.reads[reg] >= 3 + 4 && chip.reads[reg] <= 3 + 5, "unknown state: one attempt per second");
    chip.fail_read_reg = -1;
    esphome::fake_ms += 1000;
    check(chip.write_output_mask(0x02, 0) && chip.registers[1] == 0x1c, "bus back: OFF gets through, other relays kept");
    check(chip.is_warm_boot() && chip.get_config_mask() == 0xff, "bus back: actual state adopted");
  }
  // Same for a cold chip: LOW is preloaded before any direction changes.
  {
    PCA9554Component chip;
    chip.registers[1] = 0xff;
    chip.registers[3] = 0xff;
    chip.fail_read_reg = 3;
    chip.setup();
    chip.fail_read_reg = -1;
    esphome::fake_ms += 1000;
    chip.pin_mode(1, esphome::gpio::FLAG_OUTPUT);
    check(chip.registers[1] == 0 && chip.registers[3] == 0xfd, "late cold adoption preloads LOW first");
  }
  for (int reg : {1, 2}) {
    PCA9554Component chip;
    chip.registers[1] = 0xff;
    chip.registers[3] = 0xff;
    chip.fail_write_reg = reg;
    chip.setup();
    check(!chip.is_failed() && chip.status_has_warning(), "cold preload failure warns without permanent failure");
    check(chip.registers[3] == 0xff, "failed cold preload never enables output directions");
    chip.pin_mode(1, esphome::gpio::FLAG_OUTPUT);
    check(chip.registers[3] == 0xff, "persistent cold preload failure blocks direction changes");
    chip.fail_write_reg = -1;
    chip.pin_mode(1, esphome::gpio::FLAG_OUTPUT);
    check(chip.registers[1] == 0 && chip.registers[3] == 0xfd && !chip.status_has_warning(),
          "cold preload retries before enabling an output");
  }
  for (int reg : {1, 3}) {
    for (int errors : {1, 2}) {
      PCA9554Component retry;
      retry.registers[1] = 0x1e;
      retry.registers[3] = 0;
      retry.fail_read_reg = reg;
      retry.fail_read_count = errors;
      retry.setup();
      check(!retry.is_failed() && retry.is_warm_boot() && retry.writes.empty(),
            "transient boot read recovers without changing hardware");
      check(retry.reads[reg] == errors + 1 && retry.get_output_mask() == 0x1e &&
            retry.get_config_mask() == 0xff, "boot read retries adopt actual masks");
    }
  }
  PCA9554Component chip;
  chip.registers[1] = 0x1e;
  chip.registers[3] = 0;
  chip.setup();
  chip.pin_mode(1, esphome::gpio::FLAG_OUTPUT);
  check(chip.writes.empty(), "same warm pin mode does not write CONFIG");
  chip.fail_write_reg = 1;
  check(!chip.write_output_mask(0x1e, 0) && !chip.is_failed() && chip.status_has_warning(),
        "failed group write warns and remains retryable");
  check(chip.get_output_mask() == 0x1e, "failed write does not claim changed hardware state");
  chip.fail_write_reg = -1;
  check(chip.write_output_mask(0x1e, 0) && chip.registers[1] == 0 && !chip.status_has_warning(),
        "next group write recovers and clears warning");
  // An ON that landed but was reported as an error: the cache still says OFF, so OFF must be written anyway.
  chip.lost_ack = true;
  check(!chip.write_output_mask(0x01, 0x01) && chip.registers[1] == 0x01, "lost ACK: unconfirmed ON is physically on");
  chip.lost_ack = false;
  check(chip.write_output_mask(0x01, 0) && chip.registers[1] == 0, "OFF after a lost ACK is really written");
  const size_t settled = chip.writes.size();
  check(chip.write_output_mask(0x01, 0) && chip.writes.size() == settled, "a confirmed state is not rewritten");
  // Two relays share the byte: A's OFF fails and B is written before the retry. A must not come back on.
  for (bool landed : {true, false}) {
    PCA9554Component pair;
    pair.registers[1] = 0x01;
    pair.registers[3] = 0;
    pair.setup();
    pair.lost_ack = landed;
    pair.fail_write_reg = landed ? -1 : 1;
    check(!pair.write_output_mask(0x01, 0) && pair.get_output_mask() == 0x01, "shared byte: A's OFF is unconfirmed");
    pair.lost_ack = false;
    pair.fail_write_reg = -1;
    check(pair.write_output_mask(0x02, 0x02) && pair.registers[1] == 0x02, "shared byte: B's write carries A's OFF");
    check(pair.write_output_mask(0x01, 0) && pair.get_output_mask() == 0x02, "shared byte: A's retry confirms OFF");
  }
  chip.fail_write_reg = 3;
  chip.pin_mode(1, esphome::gpio::FLAG_INPUT);
  check(!chip.is_failed() && chip.status_has_warning() && chip.get_config_mask() == 0xff &&
        chip.registers[3] == 0, "failed CONFIG write preserves mask and remains retryable");
  chip.fail_write_reg = -1;
  chip.pin_mode(1, esphome::gpio::FLAG_INPUT);
  check(chip.get_config_mask() == 0xfd && chip.registers[3] == 2 && !chip.status_has_warning(),
        "next CONFIG write retries full register");
  std::printf("pca9554 boot: %d/%d passed\n", checks - fails, checks);
  return fails ? 1 : 0;
}
