"""Run focused native checks using functions extracted from the Zigbee bridge."""
from pathlib import Path
import subprocess
import sys
import re
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BRIDGE = (ROOT / "src/src/zigbee/zigbee_bridge.cpp").read_text(encoding="utf-8")
UI = (ROOT / "src/src/zigbee/zigbee_parameter.cpp").read_text(encoding="utf-8")


def function(name):
    start = BRIDGE.index(name)
    opening = BRIDGE.index("{", start)
    depth = 1
    end = opening + 1
    while depth:
        depth += (BRIDGE[end] == "{") - (BRIDGE[end] == "}")
        end += 1
    return BRIDGE[start:end]


SUPPORT = r"""
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cassert>
#define portENTER_CRITICAL(x) ((void)0)
#define portEXIT_CRITICAL(x) ((void)0)
#define SUPLA_LOG_DEBUG(...) ((void)0)
#define SUPLA_LOG_WARNING(...) ((void)0)
namespace ZigbeeBridge {
enum class MeasurementType { TemperatureHumidity, ActionTrigger };
enum class GenericAction : uint8_t { Press, DoublePress, LongPress, Release, Unknown };
struct LastCommand { uint8_t ieee[8]; uint16_t nwk, cluster; uint8_t endpoint, sequence, command;
 uint16_t payloadLength; uint8_t payload[24], capturedLength; uint32_t serial; };
struct ButtonSignature { uint8_t endpoint; uint16_t cluster; uint8_t command, length;
 uint8_t payload[24]; bool enabled; };
struct ButtonConfiguration { ButtonSignature signatures[3]; };
struct ObservedEvent { LastCommand fingerprint; uint16_t count; GenericAction action; };
constexpr uint8_t kObservedEvents=4, kMaxActionTriggerButtons=16;
bool getButtonEvidence(const uint8_t*, uint8_t, LastCommand*);
}
using namespace ZigbeeBridge;
namespace ZigbeeInterview {
struct Info { char manufacturer[33], model[33]; };
bool get(const uint8_t*, Info *info) { strcpy(info->manufacturer,"unknown"); strcpy(info->model,"unknown"); return true; }
}
bool known=false, userProfile=false, saveOK=true;
namespace ZigbeeDefinitions {
const void *suggestedMapping(const char*,const char*) { return known ? &known : nullptr; }
const void *find(const ZigbeeInterview::Info&) { return known ? &known : nullptr; }
}
int findStoredProfile(const char*,const char*) { return userProfile ? 0 : -1; }
constexpr uint8_t kStandardProfile=255, kMaxSensors=16, BASE_ROLLER_SHUTTER=64;
struct Record { uint8_t ieee[8], endpoint, channel, profileId; MeasurementType measurementType; };
Record records[16]={}; uint8_t recordCount=0;
struct Reading { uint8_t unused; } latest[16]={};
ButtonSignature buttonSignatures[16][3]={};
ObservedEvent observedEvents[4]={}; LastCommand buttonEvidence[4]={}; uint32_t observationSerial=0;
struct ButtonLearningSession { uint8_t ieee[8], action, endpoint; bool active, confirmed;
 uint32_t started, selected; } buttonLearning={};
bool discoveryPresent=true; LastCommand discovered={}; bool restartPending=false;
uint32_t now=10; uint32_t millis() { return now; }
bool isReady() { return true; }
int findRecord(const uint8_t *ieee,uint8_t ep) {
 for(uint8_t i=0;i<recordCount;++i) if(records[i].endpoint==ep && !memcmp(records[i].ieee,ieee,8)) return i;
 return -1;
}
bool recordUsesChannel(uint8_t ch) { for(uint8_t i=0;i<recordCount;++i) if(records[i].channel==ch) return true; return false; }
bool channelUsed(uint8_t ch) { return recordUsesChannel(ch); }
uint8_t freeChannel(MeasurementType) { for(uint8_t ch=1;ch<64;++ch) if(!channelUsed(ch)) return ch; return 255; }
bool saveConfig() { return saveOK; }
bool getLastCommand(LastCommand*) { return false; }
enum class LocalEvent { SinglePress, DoublePress, Hold };
struct ZigbeeEvent { uint8_t ieee[8], endpoint; struct { bool known; uint8_t value; } button;
 uint8_t recordIndex; LocalEvent event; };
ZigbeeEvent events[16]={}; unsigned eventCount=0;
void queueZigbeeEvent(const ZigbeeEvent &event) { events[eventCount++]=event; }
"""

TESTS = r"""
int main() {
 uint8_t ieee[8]={1,2,3,4,5,6,7,8}; memcpy(discovered.ieee,ieee,8);
 LastCommand command={}; memcpy(command.ieee,ieee,8); command.cluster=6; command.command=0xFD;
 command.capturedLength=command.payloadLength=1;
 ButtonConfiguration empty={};
 for(uint8_t ep=1;ep<=4;++ep) {
   command.endpoint=ep; observeGenericCommand(command);
   LastCommand evidence={}; assert(getButtonEvidence(ieee,ep,&evidence));
   assert(!observedEvents[0].count);
   assert(ZigbeeBridge::configureButtons(ieee,ep,&empty,1));
   assert(records[ep-1].endpoint==ep);
   for(const auto &signature:buttonSignatures[ep-1]) assert(!signature.enabled);
 }
 assert(recordCount==4);
 for(uint8_t i=0;i<4;++i) for(uint8_t j=i+1;j<4;++j) assert(records[i].channel!=records[j].channel);
 assert(ZigbeeBridge::beginButtonLearning(ieee,0,2));
 command.endpoint=1; observeGenericCommand(command);
 assert(!observedEvents[0].count);
 command.endpoint=2; observeGenericCommand(command); observeGenericCommand(command);
 ObservedEvent candidate={}; bool found=false;
 for(uint8_t i=0;i<4;++i) if(ZigbeeBridge::getObservedEvent(ieee,i,&candidate)) { found=true; break; }
 assert(found && candidate.count==2 && candidate.fingerprint.endpoint==2);
 LastCommand chosen={}; assert(!ZigbeeBridge::getLearningCommand(ieee,&chosen,0,true));
 assert(ZigbeeBridge::confirmButtonCandidate(candidate.fingerprint.serial));
 assert(ZigbeeBridge::getLearningCommand(ieee,&chosen,0,true));
 ButtonConfiguration staged={}; auto &signature=staged.signatures[0];
 signature.endpoint=2; signature.cluster=6; signature.command=0xFD; signature.length=1; signature.enabled=true;
 assert(!buttonSignatures[1][0].enabled); // Confirm has not written the profile.
 assert(ZigbeeBridge::configureButtons(ieee,2,&staged,1)); assert(recordCount==4);
 command.endpoint=1; assert(!dispatchLearnedCommand(command)); assert(eventCount==0);
 command.endpoint=2; assert(dispatchLearnedCommand(command)); assert(eventCount==1 && events[0].recordIndex==1);
 command.endpoint=4; assert(!dispatchLearnedCommand(command));
 staged.signatures[0].payload[0]=1; saveOK=false;
 assert(!ZigbeeBridge::configureButtons(ieee,2,&staged,1)); assert(buttonSignatures[1][0].payload[0]==0);
 saveOK=true;
 assert(ZigbeeBridge::beginButtonLearning(ieee,2,4));
 for(const auto &item:observedEvents) assert(!item.count); // Stale learning patterns are cleared.
 command.endpoint=4; command.ieee[0]=99; observeGenericCommand(command);
 for(const auto &item:observedEvents) assert(!item.count);
 ZigbeeBridge::endButtonLearning(); assert(!buttonLearning.active);
 known=true; LastCommand evidence={}; assert(!getButtonEvidence(ieee,4,&evidence));
 assert(!ZigbeeBridge::beginButtonLearning(ieee,0,4));
 known=false; userProfile=true; assert(!getButtonEvidence(ieee,4,&evidence));
 assert(!ZigbeeBridge::beginButtonLearning(ieee,0,4));
 puts("PASS: EP1-EP4, empty channels, endpoint-scoped learning/dispatch, Confirm staging, save rollback, stale/foreign traffic, priority");
}
"""

add_start = UI.index('  const bool addButton = parseDevice')
add_end = UI.index('  if (strncmp(value, "confirmcandidate:', add_start)
assert "configureButtons(" not in UI[add_start:add_end]
assert UI.index("if (!saveRequested) return;") < UI.index("? ZigbeeBridge::configureButtons(")
assert "records[recordIndex].endpoint != command.endpoint" in BRIDGE
assert "endpointOnly && previous[i].endpoint != sourceEndpoint" in BRIDGE


def generic_variant(source, enabled):
    active = True
    stack = []
    result = []
    for line in source.splitlines():
        directive = line.strip()
        if directive.startswith(("#if ", "#ifdef ", "#ifndef ")):
            condition = None
            if directive == "#ifdef SUPLA_ZIGBEE_GENERIC":
                condition = enabled
            elif directive == "#ifndef SUPLA_ZIGBEE_GENERIC":
                condition = not enabled
            stack.append((active, condition))
            active = active and (condition is not False)
        elif directive == "#else":
            parent, condition = stack[-1]
            active = parent and (condition is not True)
        elif directive == "#endif":
            active = stack.pop()[0]
        elif active and not directive.startswith("#"):
            result.append(line)
    assert not stack
    return "\n".join(result)


for enabled in (True, False):
    source = generic_variant(UI, enabled)
    source = re.sub(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|//[^\n]*|/\*[\s\S]*?\*/', '', source)
    depth = 0
    for char in source:
        depth += (char == "{") - (char == "}")
        assert depth >= 0
    assert depth == 0, "Unbalanced UI branches"
print("PASS: source gates, endpoint dispatch/removal, generic UI branch balance ON/OFF")
if "--source-only" in sys.argv:
    sys.exit(0)

parts = [SUPPORT, function("bool genericButtonDevice("), function("void observeGenericCommand("),
         function("bool dispatchLearnedCommand("), "namespace ZigbeeBridge {",
         function("bool getButtonEvidence("), function("bool beginButtonLearning("),
         function("void endButtonLearning("), function("bool confirmButtonCandidate("),
         function("bool getObservedEvent("), function("bool getLearningCommand("),
         function("bool configureButtons("), "}", TESTS]
with tempfile.TemporaryDirectory(prefix="supla-zigbee-host-") as folder:
    source = Path(folder) / "check.cpp"
    binary = Path(folder) / "check.exe"
    source.write_text("\n".join(parts), encoding="utf-8")
    subprocess.run([r"C:\Program Files\LLVM\bin\clang++.exe", "-std=c++17",
                    "-DSUPLA_ZIGBEE_GENERIC", str(source), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
