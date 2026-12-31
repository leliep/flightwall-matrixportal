"""Pinned ESP32-S3 driver: prepare the next DMA plane before starting PWM.

Only reorder setup. Clock, GDMA API, FIFO reset, dummy cycles, transfer wait,
both DMA guard delays remain identical to timerfast1. The PWM floor is 18 us
by default; separate prepare16/prepare15/prepare14/prepare13 environments select 16/15/14/13 us.
"""
from pathlib import Path
import hashlib, importlib.util
helper = Path(__file__).with_name('prepare_protomatter_fast_timer.py') if '__file__' in globals() else Path('tools/prepare_protomatter_fast_timer.py').resolve()
spec = importlib.util.spec_from_file_location('fast_timer_patch', helper)
fast = importlib.util.module_from_spec(spec)
spec.loader.exec_module(fast)
once = fast.once


def instrument_core(original, small=False):
    s = fast.core(original)
    start = s.index('  uint32_t elementsPerLine =', s.index('IRAM_ATTR void _PM_row_handler'))
    end = s.index('\n  if (core->bytesPerElement == 1) {', start)
    source = s[start:end]
    s = s[:start] + s[end:]
    s = once(s, '  // Set timer and enable LED output for data loaded on PRIOR pass:',
             '''  // The previous DMA transfer has completed before this IRQ can latch.
  // Row/plane advancement and a possible buffer swap above select the NEXT
  // source. Prepare its FIFO and descriptor with OE still disabled; leave
  // LCD_START clear so preparing GDMA cannot shift the panel yet.
''' + source + '''
  _PM_prepare_byte(core, (uint8_t*)(core->screenData + srcOffset));

  // Set timer and enable LED output for data loaded on PRIOR pass:''')
    s = once(s, '    blast_byte(core, (uint8_t*)(core->screenData + srcOffset));',
             '    _PM_launch_prepared_byte(core);')
    if small:
        # At 16 row pairs, the legacy ideal-frame cap would impose 16.65 us.
        # 350 only relaxes that software estimate: hardware minimum remains
        # 12.2 us and the explicit 13-us callback budget remains in force.
        s = once(s, '#define _PM_MAX_REFRESH_HZ 250', '#define _PM_MAX_REFRESH_HZ 350')
    return s


def instrument_s3(original):
    s = fast.s3(original)
    s = once(s, 'IRAM_ATTR static void blast_byte(Protomatter_core* core, uint8_t* data) {',
             '''// Prepare only while LCD is idle. No pixel clocks until launch below.
IRAM_ATTR static void _PM_prepare_byte(Protomatter_core* core, uint8_t* data) {''')
    s = once(s, '  LCD_CAM.lcd_user.lcd_start = 1; // Begin LCD DMA xfer',
             '''}

IRAM_ATTR static void _PM_launch_prepared_byte(Protomatter_core* core) {
  LCD_CAM.lcd_user.lcd_start = 1; // Begin LCD DMA xfer''')
    s = once(s, 'static void _PM_timerInit(Protomatter_core* core) {',
             '''// Retain the complete operation for non-pipelined callers. The scan
// handler uses prepare before PWM and launch afterwards; stop/resume setup
// remains unchanged and cannot leave an unfinished transfer behind.
IRAM_ATTR static void blast_byte(Protomatter_core* core, uint8_t* data) {
  _PM_prepare_byte(core, data);
  _PM_launch_prepared_byte(core);
}

static void _PM_timerInit(Protomatter_core* core) {''')
    return s


def prepare(library, small=False):
    for name, transform, sha in [
        ('core.c', lambda raw: instrument_core(raw, small=small), fast.timing.BASE['core.c']),
        ('arch/esp32-s3.h', instrument_s3, fast.timing.BASE['arch/esp32-s3.h']),
        ('arch/esp32-common.h', fast.common, fast.COMMON_SHA),
    ]:
        p = library / 'src' / name
        original = p.with_name(p.name + '.flightwall-original')
        if not original.exists():
            raw = p.read_bytes()
            assert hashlib.sha256(raw).hexdigest() == sha, name
            original.write_bytes(raw)
        raw = original.read_bytes()
        assert hashlib.sha256(raw).hexdigest() == sha, name
        result = transform(raw.decode())
        if p.read_text() != result:
            p.write_text(result)
    print('Pinned Protomatter: DMA preparation before PWM; clock and guards retained')


try:
    Import
except NameError:
    pass
else:
    Import('env')
    production = ('adafruit_matrixportal_esp32s3','adafruit_matrixportal_esp32s3_ota',
                  'adafruit_matrixportal_esp32s3_128x64','adafruit_matrixportal_esp32s3_128x64_ota')
    experiments = ('flightwall_128x64_dma_prepare1','flightwall_128x64_dma_prepare16',
                   'flightwall_128x64_dma_prepare15','flightwall_128x64_dma_prepare14',
                   'flightwall_128x64_dma_prepare13','flightwall_128x32_dma_prepare13')
    assert env['PIOENV'] in production + experiments
    small = env['PIOENV'] in ('adafruit_matrixportal_esp32s3','adafruit_matrixportal_esp32s3_ota',
                             'flightwall_128x32_dma_prepare13')
    prepare(Path(env.subst('$PROJECT_LIBDEPS_DIR')) / env['PIOENV'] / 'Adafruit Protomatter', small=small)
