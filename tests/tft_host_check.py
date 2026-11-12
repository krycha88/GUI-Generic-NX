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
'''.replace("SCRIPTS", json.dumps(scripts))
    subprocess.run(["node", "-"], input=javascript, text=True, check=True)


if __name__ == "__main__":
    main()
