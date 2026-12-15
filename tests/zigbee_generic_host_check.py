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
    match = re.search(re.escape(name) + r"[^;{]*\{", BRIDGE)
    assert match is not None, name
    start = match.start()
    opening = match.end() - 1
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
#include <new>
#include <memory>
#define portENTER_CRITICAL(x) ((void)0)
#define portEXIT_CRITICAL(x) ((void)0)
#define SUPLA_LOG_DEBUG(...) ((void)0)
#define SUPLA_LOG_WARNING(...) ((void)0)
namespace ZigbeeBridge {
enum class MeasurementType { Temperature=1, TemperatureHumidity, Humidity, VirtualBinary, ActionTrigger, Kpop, Relay, ElectricityMeter };
enum class RelayMeterPreset : uint8_t { Default, Disabled, Enabled, Conflict };
enum class GenericAction : uint8_t { Press, DoublePress, LongPress, Release, Unknown };
struct LastCommand { uint8_t ieee[8]; uint16_t nwk, cluster; uint8_t endpoint, sequence, command;
 uint16_t payloadLength; uint8_t payload[24], capturedLength; uint32_t serial; };
struct ButtonSignature { uint8_t endpoint; uint16_t cluster; uint8_t command, length;
 uint8_t payload[24]; bool enabled; };
struct ButtonConfiguration { ButtonSignature signatures[3]; };
struct ObservedEvent { LastCommand fingerprint; uint16_t count; GenericAction action; };
constexpr uint8_t kObservedEvents=4, kMaxActionTriggerButtons=16;
struct Source { uint8_t dp, divisor; };
struct Profile { char manufacturer[33], model[33]; MeasurementType measurementType;
 Source temperature, humidity; uint8_t batteryDp, binaryDp; uint16_t binaryFunction;
 Source kpop; uint16_t kpopCluster, kpopAttribute; uint8_t kpopUnit; };
struct ButtonProfile { char manufacturer[33], model[33]; uint8_t buttonCount;
 ButtonConfiguration buttons[kMaxActionTriggerButtons]; };
struct DiscoveredDevice { uint8_t ieee[8]; char manufacturer[33], model[33]; };
struct PortableProfileView {
 const char *manufacturer, *model; MeasurementType type; uint8_t endpoint;
 RelayMeterPreset meter; const ButtonProfile *buttons; Source temperature, humidity, kpop;
 uint16_t kpopCluster, kpopAttribute; uint8_t batteryDp, binaryDp;
 uint16_t binaryFunction; uint8_t kpopUnit;
};
constexpr size_t kMaxButtonProfileBytes = 1444;
constexpr size_t kMaxPortableProfileBytes = 8192;
constexpr uint8_t kPortableVersion=1, kPortableButton='B', kPortableRelay='R', kPortableSensor='S';
constexpr uint8_t kMaxStoredButtonProfiles=128;
uint8_t persistedProfiles[kMaxPortableProfileBytes]={kPortableVersion};
size_t persistedProfilesSize=1;
std::unique_ptr<uint8_t[]> readPortableProfiles(size_t &size, bool editable=false) {
 size=persistedProfilesSize;
 auto data=std::make_unique<uint8_t[]>(editable ? kMaxPortableProfileBytes : size);
 memcpy(data.get(),persistedProfiles,size);
 return data;
}
bool writePortableProfiles(const uint8_t *data,size_t size) {
 memcpy(persistedProfiles,data,size);
 persistedProfilesSize=size;
 return true;
}
constexpr uint8_t kMaxTuyaPresetButtons = 6;
bool getButtonEvidence(const uint8_t*, uint8_t, LastCommand*);
}
using namespace ZigbeeBridge;
namespace Supla {
struct BinarySensorChannel { bool isFunctionValid(uint16_t function) { return function == 1; } };
}
namespace ZigbeeInterview {
struct Info { char manufacturer[33], model[33]; };
bool get(const uint8_t *ieee, Info *info) {
 strcpy(info->manufacturer,ieee[0]==99 ? "other" : "unknown");
 strcpy(info->model,"unknown"); return true;
}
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
int findRecord(const uint8_t *ieee,uint8_t ep,MeasurementType type) {
 for(uint8_t i=0;i<recordCount;++i)
   if(records[i].measurementType==type && records[i].endpoint==ep && !memcmp(records[i].ieee,ieee,8)) return i;
 return -1;
}
bool recordUsesChannel(uint8_t ch) { for(uint8_t i=0;i<recordCount;++i) if(records[i].channel==ch) return true; return false; }
bool channelUsed(uint8_t ch) { return recordUsesChannel(ch); }
uint8_t freeChannel(MeasurementType) { for(uint8_t ch=1;ch<64;++ch) if(!channelUsed(ch)) return ch; return 255; }
bool saveConfig() { return saveOK; }
bool getLastCommand(LastCommand*) { return false; }
RelayMeterPreset importedRelayMeter(const char *, const char *, uint8_t) { return RelayMeterPreset::Default; }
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
 userProfile=false;
 assert(validTuyaButtonMapping("012012",2));
 assert(validTuyaButtonMapping("012012012",3));
 assert(validTuyaButtonMapping("012012012012",4));
 assert(validTuyaButtonMapping("012012012012012012",6));
 assert(!validTuyaButtonMapping("012012012012",6));
 assert(!validTuyaButtonMapping("012012012012012012012",7));
 assert(validTuyaButtonMapping("01-102210201",4));
 assert(!validTuyaButtonMapping("012012012011",4));
 assert(!validTuyaButtonMapping("012012012---",4));
 assert(!validTuyaButtonMapping("01201201201",4));

 ButtonConfiguration matrix[4]={};
 for(uint8_t ep=0;ep<4;++ep) for(uint8_t action=0;action<3;++action) {
   auto &entry=matrix[ep].signatures[action];
   entry.endpoint=ep+1; entry.cluster=6; entry.command=0xFD;
   entry.length=1; entry.payload[0]=action; entry.enabled=true;
 }
 ButtonProfile portable={}; strcpy(portable.manufacturer,"other manufacturer");
 strcpy(portable.model,"learned remote"); portable.buttonCount=4;
 memcpy(portable.buttons,matrix,sizeof(matrix));
 portable.buttons[2].signatures[0].cluster=0xEF00;
 portable.buttons[2].signatures[0].command=0xFF;
 portable.buttons[2].signatures[0].length=6;
 portable.buttons[2].signatures[0].payload[1]=0x04;
 uint8_t wire[1444]={}; const size_t size=encodeButtonProfile(portable,wire,sizeof(wire));
 assert(size); ButtonProfile restored={};
 assert(decodeButtonProfile(wire,size,&restored));
 assert(!strcmp(restored.manufacturer,portable.manufacturer));
 assert(!strcmp(restored.model,portable.model));
 assert(restored.buttonCount==4);
 assert(restored.buttons[2].signatures[0].cluster==0xEF00);
 assert(restored.buttons[2].signatures[0].command==0xFF);
 assert(restored.buttons[2].signatures[0].length==6);
 assert(restored.buttons[2].signatures[0].payload[1]==0x04);
 assert(!decodeButtonProfile(wire,size-1,&restored));
 wire[0]=0xFF;
 assert(!decodeButtonProfile(wire,size,&restored));
 portable.buttons[1].signatures[1]=portable.buttons[1].signatures[0];
 assert(!encodeButtonProfile(portable,wire,sizeof(wire)));
 const uint8_t second[8]={8,7,6,5,4,3,2,1};
 assert(configureButtons(ieee,1,matrix,4)); assert(recordCount==4);
 assert(configureButtons(second,1,matrix,4)); assert(recordCount==8);
 assert(configureButtons(ieee,1,matrix,4)); assert(recordCount==8);
 DiscoveredDevice next={}; next.ieee[0]=9;
 strcpy(next.manufacturer,"unknown"); strcpy(next.model,"unknown");
 assert(suggestButtonProfile(next,&restored)); assert(restored.buttonCount==4);
 strcpy(next.manufacturer,"different");
 assert(!suggestButtonProfile(next,&restored));
 strcpy(next.manufacturer,"unknown");
 for(uint8_t device=0;device<2;++device) {
   memcpy(command.ieee,device ? second : ieee,8);
   eventCount=0;
   for(uint8_t ep=0;ep<4;++ep) for(uint8_t action=0;action<3;++action) {
     command.endpoint=ep+1; command.payload[0]=action;
     assert(dispatchLearnedCommand(command));
     assert(events[eventCount-1].recordIndex==device*4+ep);
     assert(events[eventCount-1].event==static_cast<LocalEvent>(action));
   }
   assert(eventCount==12);
 }
 matrix[3].signatures[0].enabled=false;
 saveOK=false;
 assert(!configureButtons(ieee,1,matrix,4));
 assert(buttonSignatures[3][0].enabled && buttonSignatures[7][0].enabled);
 saveOK=true;
 assert(configureButtons(ieee,1,matrix,4));
 assert(!buttonSignatures[3][0].enabled && buttonSignatures[7][0].enabled);
 assert(!suggestButtonProfile(next,&restored));
 assert(recordCount==8);
 records[recordCount++] = {{1,2,3,4,5,6,7,8},1,20,kStandardProfile,MeasurementType::Relay};
 assert(suggestRelayMeter(next.ieee,1)==RelayMeterPreset::Disabled);
 assert(suggestRelayMeter(next.ieee,2)==RelayMeterPreset::Default);
 assert(suggestRelayMeter(ieee,1)==RelayMeterPreset::Default);
 records[recordCount++] = {{1,2,3,4,5,6,7,8},1,21,kStandardProfile,MeasurementType::ElectricityMeter};
 assert(suggestRelayMeter(next.ieee,1)==RelayMeterPreset::Enabled);
 const uint8_t otherMaker[8]={99};
 assert(suggestRelayMeter(otherMaker,1)==RelayMeterPreset::Default);
 records[recordCount++] = {{8,7,6,5,4,3,2,1},1,22,kStandardProfile,MeasurementType::Relay};
 assert(suggestRelayMeter(next.ieee,1)==RelayMeterPreset::Conflict);
 uint8_t bundle[128]={};
 ConfigBuffer out{bundle,sizeof(bundle)}; assert(out.write(1));
 uint8_t relay[68]={}; ConfigBuffer relayData{relay,sizeof(relay)};
 assert(writePortableIdentity(relayData,"maker","socket"));
 assert(relayData.write(1));
 assert(relayData.write(static_cast<uint8_t>(RelayMeterPreset::Disabled)));
 assert(appendPortableItem(out,'R',relay,relayData.position));
 assert(appendPortableItem(out,'R',relay,relayData.position)); // duplicate collapses
 uint8_t sensor[82]={}; ConfigBuffer sensorData{sensor,sizeof(sensor)};
 assert(writePortableIdentity(sensorData,"maker","sensor"));
 const uint8_t fields[16]={1,1,10};
 assert(sensorData.write(fields,sizeof(fields)));
 assert(appendPortableItem(out,'S',sensor,sensorData.position));
 ConfigBuffer in{bundle,out.position,1};
 PortableItem item={}; Profile identity={}; uint8_t ep; RelayMeterPreset setting;
 assert(nextPortableItem(in,item) && item.tag=='R');
 assert(decodePortableRelay(item,identity,ep,setting));
 assert(ep==1 && setting==RelayMeterPreset::Disabled && !strcmp(identity.model,"socket"));
 assert(nextPortableItem(in,item) && item.tag=='S');
 Profile decoded={};
 assert(readPortableSensor(item,decoded));
 assert(decoded.temperature.dp==1 && decoded.temperature.divisor==10);
 assert(!in.available());
 ConfigBuffer truncated{bundle,out.position-1,1};
 assert(nextPortableItem(truncated,item));
 assert(!nextPortableItem(truncated,item));
 assert(importPortableProfiles(bundle,out.position));
 const size_t beforeDuplicate=persistedProfilesSize;
 assert(importPortableProfiles(bundle,out.position));
 assert(persistedProfilesSize==beforeDuplicate);
 assert(!importPortableProfiles(bundle,out.position-1));
 assert(persistedProfilesSize==beforeDuplicate);
 portable.buttons[1].signatures[1]=matrix[1].signatures[1];
 assert(saveButtonProfile(portable));
 assert(getButtonProfile(0,&restored) && restored.buttonCount==4);
 assert(!getButtonProfile(1,&restored));
 assert(importPortableProfiles(bundle,out.position));
 portable.buttons[0].signatures[0].enabled=false;
 assert(saveButtonProfile(portable));
 assert(getButtonProfile(0,&restored) && !restored.buttons[0].signatures[0].enabled);
 assert(containsButtonMapping(portable,restored));
 restored.buttonCount=1;
 assert(containsButtonMapping(portable,restored));
 restored.buttons[0].signatures[1].payload[0]=0xff;
 assert(!containsButtonMapping(portable,restored));
 assert(!getButtonProfile(1,&restored));
 ConfigBuffer persisted{persistedProfiles,persistedProfilesSize,1};
 assert(nextPortableItem(persisted,item) && item.tag=='R');
 assert(nextPortableItem(persisted,item) && item.tag=='S');
 unsigned shown=0;
 assert(visitPortableProfiles(persistedProfiles,persistedProfilesSize,
   [](const PortableProfileView &profile,void *context) {
     auto &count=*static_cast<unsigned *>(context);
     if(count==0) assert(profile.type==MeasurementType::Relay && profile.endpoint==1 &&
                         profile.meter==RelayMeterPreset::Disabled);
     if(count==1) assert(profile.type==MeasurementType::Temperature && profile.temperature.dp==1);
     if(count==2) assert(profile.type==MeasurementType::ActionTrigger && profile.buttons->buttonCount==4);
     ++count;
   },&shown));
 assert(shown==3);
 puts("PASS: TS0044 matrix dispatch, independent instances, repeated apply, edit rollback");
 puts("PASS: EP1-EP4, empty channels, endpoint-scoped learning/dispatch, Confirm staging, save rollback, stale/foreign traffic, priority");
}
"""

add_start = UI.index('  const bool addButton = parseDevice')
add_end = UI.index('  if (strncmp(value, "confirmcandidate:', add_start)
assert "configureButtons(" not in UI[add_start:add_end]
assert UI.index("if (!saveRequested) return;") < UI.index("? ZigbeeBridge::configureButtons(")
assert "records[recordIndex].endpoint != command.endpoint" in BRIDGE
assert "endpointOnly && previous[i].endpoint != sourceEndpoint" in BRIDGE
remove = function("bool removeDevice(")
assert remove.index("retainRemovedProfiles(ieee, endpointOnly)") < remove.index("recordCount = 0")
assert "--profileCount" not in remove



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

parts = [SUPPORT, function("struct ConfigBuffer") + ";", function("bool genericButtonDevice("), function("void observeGenericCommand("),
         function("bool dispatchLearnedCommand("), "namespace ZigbeeBridge {",
         function("bool getButtonEvidence("), function("bool beginButtonLearning("),
         function("void endButtonLearning("), function("bool confirmButtonCandidate("),
         function("bool getObservedEvent("), function("bool getLearningCommand("),
         function("bool validTuyaButtonMapping("), function("size_t encodeButtonProfile("),
         function("bool decodeButtonProfile("), function("bool captureButtonProfile("),
         function("bool suggestButtonProfile("), function("bool configureButtons("), function("RelayMeterPreset suggestRelayMeter("),
         function("struct PortableItem") + ";", function("bool nextPortableItem("),
         function("bool appendPortableItem("),
         function("bool readPortableIdentity("),
         function("bool writePortableIdentity("), function("bool decodePortableRelay("),
         function("bool readPortableSensor("), function("bool portableCatalogFits("),
         function("bool getButtonProfile("), function("bool saveButtonProfile("),
         function("bool validatePortableProfiles("), function("bool importPortableProfiles("), function("bool containsButtonMapping("), function("bool visitPortableProfiles("), "}", TESTS]
with tempfile.TemporaryDirectory(prefix="supla-zigbee-host-") as folder:
    source = Path(folder) / "check.cpp"
    binary = Path(folder) / "check.exe"
    source.write_text("\n".join(parts), encoding="utf-8")
    subprocess.run([r"C:\Program Files\LLVM\bin\clang++.exe", "-std=c++17",
                    "-DSUPLA_ZIGBEE_GENERIC", str(source), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
