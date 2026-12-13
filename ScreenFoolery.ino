//#include <Wire.h>
#include <stdint.h> //for header-specific stuff
#include "bitbash.h"
#include "arduinoutils.h"

void setup(){
  Serial.begin(9600);
  while (!Serial && millis() < 3000) {}
  /*
  const uint8_t testCommands[] = {
      0x8D, 0x14, //Enable the charge pump
      0xAF, //turn the display on
      0xA5 //turn on every single pixel regardless of what's in ram
  };
  while (!Serial && millis() < 3000) {}
  I2Cerror result = OLED::BashCommands(testCommands, 4);
  I2CPrintError(result);*/
}

//Apparently heap allocation in the loop is a big no-no

void loop(){
    serialcommands::ReadSerialCommands();
}