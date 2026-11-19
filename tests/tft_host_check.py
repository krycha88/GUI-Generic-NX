# SPDX-FileCopyrightText: 2026 OpenAI
# SPDX-License-Identifier: GPL-3.0-or-later

"""Exercise production TFT GUI scripts without compilation."""
from pathlib import Path
import json
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def main():
    source = (ROOT / "src/src/display/tft_ili9341.cpp").read_text(encoding="utf-8")
    scripts = [script for script in re.findall(r'sender->send\(R"JS\((.*?)\)JS"\);', source, re.S)
               if "const normal=document.getElementById('tft_brightness')" in script]
    assert len(scripts) == 1
    visibility = [script for script in re.findall(r'sender->send\(R"JS\((.*?)\)JS"\);', source, re.S)
                  if "s.hidden=t.value!=" in script]
    assert len(visibility) == 1
    assert re.search(
        r'touchReader\.begin\(SPI, touchCs\);\s+touchReady = true;\s+touchSharesSpi = true;',
        source,
    )
    poll = source.split('void TftIli9341::pollTouch()', 1)[1]
    assert re.search(
        r'if \(touchSharesSpi && oledConfig\.type == TFT_ST7796_4_0\)\s+'
        r'tft->sendCommand\(ST77XX_NOP\);\s+digitalWrite\(pins\[2\], HIGH\);\s+'
        r'down = touchReader\.read\(raw\);',
        poll,
    )
    touch_pins = source.split('bool readTouchPins(', 1)[1].split('\n}\n}', 1)[0]
    predicate = re.search(r'return (cs >= 0[^;]+);', touch_pins)[1].replace('&&', 'and')
    for pins, expected in [
        ((33, 39, -1, -1), True),  # Shared bus, no separate pins.
        ((33, 39, 32, 25), True),  # CYD separate bus.
        ((33, 39, 32, -1), False),
        ((33, 39, -1, 25), False),
        ((-1, 39, 32, 25), False),
        ((33, -1, 32, 25), False),
    ]:
        assert eval(predicate, {"__builtins__": {}}, dict(zip(('cs', 'miso', 'mosi', 'sck'), pins))) == expected
    mapping = (ROOT / "src/src/template/template_board.cpp").read_text(encoding="utf-8")
    for role, template in [('CHANNEL_TOUCH_MOSI', 'SuplaTouchMosi'), ('CHANNEL_TOUCH_SCK', 'SuplaTouchSck')]:
        assert f'case {template}: return getFunctionByType({role});' in mapping
        assert f'case {role}: return {template};' in mapping
    print('Touch shared/separate bus validation and template round-trip mappings: PASS')
    header = (ROOT / "src/src/display/tft_ili9341.h").read_text(encoding="utf-8")
    scratch = int(re.search(r'uint8_t scratch\[(\d+)\]', header)[1])
    flush = source.split('bool TftIli9341::flush()', 1)[1].split('void TftIli9341::identifyTouch', 1)[0]
    pixels = int(re.search(r'uint16_t pixels\[(\d+)\]', flush)[1])
    assert 'list ? (tileBounds(7, 8).height + 7) & ~7' in source
    assert 'height = list ? regionHeight' in source
    assert 'bounds.height < height ? bounds.height : height' in flush
    assert 'bounds.y + scanLine' in flush
    assert 'pending = scanLine < listHeight;' in flush
    iterate = source.split('void TftIli9341::iterateAlways()', 1)[1]
    assert re.search(
        r'if \(!pending \|\| oledConfig\.type != TFT_ST7796_4_0\)\s+'
        r'pollTouch\(\);\s+const bool flushing = flush\(\);',
        iterate,
    )
    arc = source.split('const int16_t extent = radius + 3;', 1)[1]
    arc_pixels = int(re.search(r'uint16_t pixels\[(\d+)\]', arc)[1])
    for width, height in [(320, 480), (480, 320)]:
        assert pixels >= width
        max_radius = (width * 3 // 5 - 24) // 2 if width > height else (width - 40) // 2
        assert arc_pixels >= 2 * (max_radius + 3) + 1
        for bar in [0, 24]:
            view_height = height - bar
            row_edges = [row * view_height // 8 for row in range(9)]
            list_height = (row_edges[-1] - row_edges[-2] + 7) & ~7
            assert width * list_height // 8 <= scratch
            for top, bottom in zip(row_edges, row_edges[1:]):
                assert min(bottom - top, list_height) == bottom - top
            for tiles in [1, 2, 4, 8]:
                scale = 1 if tiles == 8 else 2
                columns = 2 if tiles == 4 else 1
                rows = 8 if tiles == 8 else 1 if tiles == 1 else 2
                assert (width // (columns * scale)) * (((height - bar) // (rows * scale)) & ~7) // 8 <= scratch
    javascript = r'''
const assert=require('node:assert/strict'), vm=require('node:vm');
const elements={};
for(const key of ['tft_brightness','tft_idle_brightness','tft_number_enabled','tft_number_value','tft_touch_enabled','tft_touch_settings','tft_touch_swipe_enabled','tft_touch_value','tft_touch_swipe_value'])
  elements[key]={id:key,value:0,checked:false,events:{},addEventListener(name,callback){this.events[name]=callback}};
elements.tft_brightness.value=100;
elements.tft_idle_brightness.value=100;
const document={getElementById:key=>elements[key]};
for(const script of SCRIPTS) vm.runInNewContext(script,{document});
assert.equal(Number(elements.tft_idle_brightness.max),100);
for(const [normal,expected] of [[90,90],[50,50],[15,15],[10,10],[0,0]]) {
  elements.tft_brightness.value=normal;
  elements.tft_brightness.events.input();
  assert.equal(Number(elements.tft_idle_brightness.max),expected);
  assert.equal(Number(elements.tft_idle_brightness.value),expected);
}
assert.equal(elements.tft_number_value.value,'0');
for(const checked of [true,false]) {
  elements.tft_number_enabled.checked=checked;
  elements.tft_number_enabled.events.change();
  assert.equal(elements.tft_number_value.value,checked?'1':'0');
}
console.log('TFT GUI brightness limits and numbering checkbox: PASS');
elements.oled_type={value:'5',events:{},addEventListener(name,callback){this.events[name]=callback}};
elements.tft_spi={};
vm.runInNewContext(VISIBILITY,{document});
for(const [type,hidden] of [['6',false],['5',false],['4',false],['0',true],['3',true],['6',false]]) {
  elements.oled_type.value=type;
  elements.oled_type.events.change();
  assert.equal(elements.tft_spi.hidden,hidden);
  assert.equal(elements.tft_spi.disabled,hidden);
}
console.log('TFT controller selection and 320x480/480x320 buffer bounds: PASS');
'''.replace("SCRIPTS", json.dumps(scripts)).replace("VISIBILITY", json.dumps(visibility[0]))
    subprocess.run(["node", "-"], input=javascript, text=True, check=True)


if __name__ == "__main__":
    main()
