# Persistent structure field inventory

Source definitions with comments removed; nested structure fields retain their protocol meaning. See AUDIT.md for ownership, storage, and removal decisions.

## TChannelConfig_HVAC
```cpp
typedef struct {
  union {
    _supla_int_t MainThermometerChannelId;
                                                                            
                                                        
    unsigned char MainThermometerChannelNo;
  };

  union {
    _supla_int_t AuxThermometerChannelId;
    unsigned char
        AuxThermometerChannelNo;                                               
                                                                               
  };

  union {
    _supla_int_t BinarySensorChannelId;
    unsigned char
        BinarySensorChannelNo;                                               
                                                                           
  };

                                     
  unsigned char AuxThermometerType;
  unsigned char AntiFreezeAndOverheatProtectionEnabled;
                                             
  unsigned _supla_int16_t AvailableAlgorithms;
                                            
  unsigned _supla_int16_t UsedAlgorithm;
                                                                          
                                                                               
                  
                                          
  unsigned _supla_int16_t MinOnTimeS;                                        
                                                     
  unsigned _supla_int16_t MinOffTimeS;                                       
                                                      
  signed char OutputValueOnError;                                              
  unsigned char Subfunction;                                      
  unsigned char TemperatureSetpointChangeSwitchesToManualMode;             
                                                                               
  unsigned char AuxMinMaxSetpointEnabled;                              
                                                                      
                                                                           
                                                                            
                        
  unsigned char UseSeparateHeatCoolOutputs;                              
  HvacParameterFlags ParameterFlags;

  union {
    _supla_int_t MasterThermostatChannelId;
    struct {
      unsigned char MasterThermostatIsSet;                    
      unsigned char MasterThermostatChannelNo;
    };             
  };

  union {
    _supla_int_t HeatOrColdSourceSwitchChannelId;
    struct {
      unsigned char HeatOrColdSourceSwitchIsSet;                    
      unsigned char HeatOrColdSourceSwitchChannelNo;
    };             
  };

  union {
    _supla_int_t PumpSwitchChannelId;
    struct {
      unsigned char PumpSwitchIsSet;                    
      unsigned char PumpSwitchChannelNo;
    };             
  };

                                                                       
                                                            
                                                                  
                                           
  unsigned char TemperatureControlType;                                         

  unsigned char LocalUILockingCapabilities;                    
  unsigned char LocalUILock;                                   

                                                                
                              
  _supla_int16_t MinAllowedTemperatureSetpointFromLocalUI;
  _supla_int16_t MaxAllowedTemperatureSetpointFromLocalUI;
  unsigned char Reserved[48 - sizeof(HvacParameterFlags) -
                         sizeof(_supla_int_t) - sizeof(_supla_int_t) -
                         sizeof(_supla_int_t) - sizeof(unsigned char) -
                         sizeof(unsigned char) - sizeof(unsigned char) -
                         sizeof(_supla_int16_t) - sizeof(_supla_int16_t)];
  THVACTemperatureCfg Temperatures;
} TChannelConfig_HVAC;
```

## THVACTemperatureCfg
```cpp
typedef struct {
  unsigned _supla_int_t Index;                                             
                                         
  _supla_int16_t Temperature[24];
} THVACTemperatureCfg;
```

## TChannelConfig_WeeklySchedule
```cpp
typedef struct {
               
  TWeeklyScheduleProgram Program[SUPLA_WEEKLY_SCHEDULE_PROGRAMS_MAX_SIZE];
                                                                              
                                                                              
                  
                  
                  
                  
                                                     
                                                     
                                                            
  unsigned char Quarters[SUPLA_WEEKLY_SCHEDULE_VALUES_SIZE / 2];          
} TChannelConfig_WeeklySchedule;
```

## TWeeklyScheduleProgram
```cpp
typedef struct {
  unsigned char Mode;                               
                                                    
                                                      
  union {
    _supla_int16_t SetpointTemperatureHeat;                              
    _supla_int16_t Value1;
                                                                               
                                                                           
    unsigned _supla_int16_t RelayModeDurationS;
  };
  union {
    _supla_int16_t SetpointTemperatureCool;                              
    _supla_int16_t Value2;
                                                                             
                                                                                
    unsigned _supla_int16_t RelayOppositeModeDurationS;
  };
} TWeeklyScheduleProgram;
```

## THVACValue
```cpp
typedef struct {
  unsigned char IsOn;                                                
  unsigned char Mode;                     
  _supla_int16_t
      SetpointTemperatureHeat;                                             
  _supla_int16_t
      SetpointTemperatureCool;                                               
  unsigned _supla_int16_t Flags;                           
} THVACValue;
```

## ChannelConfig — src/src/device/device_types.h
```cpp
struct __attribute__((packed)) ChannelConfig {
  int8_t gpio;
  ChannelType type;
  uint8_t group;
  uint8_t buttonType;
  uint8_t suplaChannelNumber;
};
```

## I2CSensorConfig — src/src/device/device_types.h
```cpp
struct __attribute__((packed)) I2CSensorConfig {
  I2CSensorType type;
  bool enabled;
  uint8_t suplaChannelNumber;
};
```

## ConfigData — src/src/device/device_config.h
```cpp
struct __attribute__((packed)) ConfigData {
  uint8_t channelCount;
  ChannelConfig channels[MAX_CHANNELS];

  uint8_t i2cSensorCount;
  I2CSensorConfig i2cSensors[MAX_I2C_SENSORS];
};
```

## OledConfig — src/src/display/oled.h
```cpp
struct OledConfig {
  uint8_t type;
  uint8_t brightness;
  uint16_t backlightTime;                                   
  uint16_t screenTime;                                                  
  char text[OLED_MAX_FRAMES][TEXT_BUF_SIZE];
};
```

## Settings — src/src/sensor/direct_links.cpp
```cpp
struct Settings {
  char url[UrlSize] = {};
  uint16_t interval = 60;
  uint8_t type = Temperature;
  uint8_t enabled = 0;
};
```

## NetifConfigBlob — lib/supla-device/src/supla/network/netif_config.h
```cpp
struct NetifConfigBlob {
  uint8_t version = NETIF_CONFIG_BLOB_VERSION;
  uint8_t ipMode = static_cast<uint8_t>(NetifIpMode::DHCP);
  uint8_t reserved[2] = {};
  uint32_t ip = 0;                                       
  uint32_t netmask = 0;                                  
  uint32_t gateway = 0;                                  
  uint32_t dns1 = 0;                                     
  uint32_t dns2 = 0;                                     
};
```
