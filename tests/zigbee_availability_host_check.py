"""Check shared APS-failure availability and recovery using actual handlers."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
code = (root / "src/src/zigbee/zigbee_interview.cpp").read_text(encoding="utf-8")
bridge = (root / "src/src/zigbee/zigbee_bridge.cpp").read_text(encoding="utf-8")
def function(signature):
    start = code.index(signature)
    opening = code.index("{", start)
    end, depth = opening+1, 1
    while depth:
        depth += (code[end] == "{") - (code[end] == "}")
        end += 1
    return code[start:end]

support = r'''
#include <stdint.h>
#include <stddef.h>
extern "C" int memcmp(const void *a, const void *b, size_t n) {
 auto x=static_cast<const unsigned char *>(a), y=static_cast<const unsigned char *>(b);
 for(size_t i=0;i<n;++i) if(x[i]!=y[i]) return x[i]-y[i]; return 0;
}
#define portEXIT_CRITICAL(x) ((void)0)
#define CHECK(x) if(!(x)) return __LINE__
'''
condition = bridge[bridge.index("    const bool online = !device.transmissionFailed"):bridge.index("    for (uint8_t j = 0; j < recordCount; ++j)\n      if (memcmp(records[j].ieee, device.ieee, 8) == 0)\n        if (auto *channel")]
stub = r'''
#define portENTER_CRITICAL(x) ((void)0)
enum class NetworkState { Joined, Rejoined, Left, Saved };
namespace ZigbeeInterview { using ::NetworkState; }
enum class State { Joined };
struct Device { uint8_t ieee[8]; uint16_t nwk; uint32_t lastSeen; NetworkState state; bool transmissionFailed; };
struct Slot { Device network; State state; bool queued; } slots[2]={};
int active=-1;
uint32_t millis() { return 1000; }
int findSlot(const uint8_t *ieee) { for(int i=0;i<2;++i) if(!memcmp(ieee,slots[i].network.ieee,8)) return i; return -1; }
bool online(const Device &device) {
'''
tests = r'''
int main() {
 slots[0].network.ieee[0]=1; slots[1].network.ieee[0]=2;
 for(auto &s:slots) { s.network.nwk=0x1234; s.network.state=NetworkState::Rejoined; }
 CHECK(online(slots[0].network));
 onTransmissionFailure(slots[0].network.ieee);
 CHECK(!online(slots[0].network)); CHECK(online(slots[1].network));
 CHECK(!online(slots[0].network)); // cached NWK must not undo failure
 onReport(slots[0].network.ieee,0x1234);
 CHECK(online(slots[0].network));
 slots[0].network.state=NetworkState::Left;
 onReport(slots[0].network.ieee,0x1234); CHECK(!online(slots[0].network));
 return 0;
}
'''
lighting = bridge[bridge.index("class ZigbeeLighting :"):bridge.index("bool sendZclLocked(uint16_t shortAddress", bridge.index("class ZigbeeLighting :"))]
assert "channel.setStateOnline();" not in lighting
assert "if (confirm.status != 0)" in bridge and "ZigbeeInterview::onTransmissionFailure(ieee);" in bridge
with tempfile.TemporaryDirectory(prefix="supla-availability-") as folder:
    source, binary = Path(folder)/"check.cpp", Path(folder)/"check.exe"
    source.write_text(support + stub + condition + "return online;}\n" + function("void onReport(") + function("void onTransmissionFailure(") + tests, encoding="utf-8")
    subprocess.run([r"C:\Program Files\LLVM\bin\clang++.exe", "-fuse-ld=lld", "-nostdlib", "-fno-builtin", "-fno-stack-protector", str(source), "-Xlinker", "/entry:main", "-Xlinker", "/subsystem:console", "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print("PASS: failure persists despite cached NWK, independent devices, received-frame recovery, Left stays offline")
