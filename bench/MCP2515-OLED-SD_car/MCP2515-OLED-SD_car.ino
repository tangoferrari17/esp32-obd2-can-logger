#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <SPI.h>
#include <mcp2515.h>
#define DISABLE_FS_H_WARNING
#include "SdFat.h"

//Display Setup
const int PIN_I2C_SDA = 33;
const int PIN_I2C_SCL = 32;
Adafruit_SSD1306 display(128, 64, &Wire, -1);

//MCP2515 Setup
const int PIN_SCK = 18, PIN_MISO = 19, PIN_MOSI = 23;
const int PIN_CAN_CS = 5;
const int PIN_SD_CS = 15;  // held HIGH so the SD card stays off the bus
MCP2515 can(PIN_CAN_CS);

//Variables
int rpm = 0;
FsFile logFile;
SdFat sd;

void setup() {
  // Setup wires, display, SPI, I2C bus, and Serial Monitor
  Serial.begin(115200);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  SPI.begin(18,19,23);
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);

  //Wake up screen
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { 
    Serial.println("OLED not found"); 
    for(;;);
    }
  display.clearDisplay();                 // wipe the buffer in RAM
  display.setTextSize(1);                 // 1 = 6x8 pixels per character
  display.setTextColor(SSD1306_WHITE);    // monochrome screen: WHITE = pixel on, 
  display.setCursor(0, 0);                // top-left corner
  display.println("Screen Ready");
  display.display();

  //Start SD Card
  pinMode(PIN_CAN_CS, OUTPUT);
  digitalWrite(PIN_CAN_CS, HIGH);
  if(!sd.begin(SdSpiConfig(PIN_SD_CS, SHARED_SPI, SD_SCK_MHZ(16)))) { //Initalizes, check for true
    Serial.println("Something went wrong with SD Card.");
    sd.initErrorPrint(&Serial);  // prints the actual reason it failed
  }
  dumpLog();

  if(sd.exists("/Mini_12_11.csv")) {
    logFile = sd.open("/Mini_12_11.csv", O_WRONLY | O_CREAT | O_APPEND);
  }//Check if log exsists
  else{
    logFile = sd.open("/Mini_12_11.csv", O_WRONLY | O_CREAT | O_APPEND);
      // Now write header
    String header = "Trial 1";
    logFile.println(header);
  }  //If not, add header
  if(!logFile) Serial.println("File failed to open");

  //Start CAN chip, check that it initializes okay
  MCP2515::ERROR status;

  status = can.reset();
  if (status == MCP2515::ERROR_OK) 
    status = can.setBitrate(CAN_500KBPS, MCP_8MHZ);
  if (status == MCP2515::ERROR_OK) 
    status = can.setNormalMode(); //Loopback for bench, Normal for car
  if (status == MCP2515::ERROR_OK) {
    Serial.println("CAN Initialized!");
  } 
  else {
    Serial.print("CAN Failed with error code: ");
    Serial.println(status); // Prints the enum value of the failure, view Arduino_Reference.txt for enum converts
  }
  //If Screen Ready and CAN Initialized, setup is complete!
  delay(1500);
  showText("Sending Message...");
  delay(700);
}

// Show one line of text on the OLED.
// const char* msg = "text in quotes"
void showText(const char* msg) {
  display.clearDisplay();   
  display.setCursor(0, 0);  
  display.println(msg);     
  display.display();        
}
bool sendRequest() {
  can_frame tx{};   
  tx.can_id  = 0x7DF;   
  tx.can_dlc = 8; 
  // Loopback version of this array: {0x04, 0x41, 0x0C, 0x1A, 0xF8, 0, 0, 0}
  const uint8_t req[8] = {0x02, 0x01, 0x0C, 0, 0, 0, 0, 0} ;
  memcpy(tx.data, req, 8);  
  MCP2515::ERROR err = can.sendMessage(&tx);
  if (err != MCP2515::ERROR_OK) {   // try to send; anything but OK = failure
    Serial.println("FAIL: send");
    Serial.println(err);
    return false;
  }
  return true;
}
bool checkReturn(const can_frame &f) {
  return f.can_id == 0x7E8 && f.data[2] == 0x0C;
}


void dumpLog(){
  FsFile f = sd.open("/Mini_12_11.csv", O_RDONLY);
  while(f.available()){
    char temp = f.read();
    Serial.write(temp);
  }
  f.close();
}

// *******************************************//
// *******************************************//
// ***************LOOP BELOW******************// 
// *******************************************//
// *******************************************//

void loop() {
  static uint32_t lastRequest = 0;

  // millis() = ms since power-up.
  if (millis() - lastRequest >= 200) {
    lastRequest = millis();          // restart the 200 ms stopwatch
    rpm = -1;
    if (!sendRequest()) {            
      showText("Failed to send");
      return;                       
    }

    // ---- Part 2: wait for the reply and look for OUR frame ----
    can_frame rx{};                  // empty frame that readMessage will fill in
    bool got = false;                // turns true when we find our frame
    uint32_t t0 = millis();          // stopwatch for the wait

    // Keep checking the mailbox for up to 100 ms, but stop early once we found it.
    while (!got && millis() - t0 < 100) {
      if (can.readMessage(&rx) == MCP2515::ERROR_OK) {   // mailbox gave us a frame (ANY frame)
        if (checkReturn(rx)) {                           // is it OURS?
          rpm = ((rx.data[3] * 256) + rx.data[4]) / 4;   // yes -> decode: ((A*256)+B)/4
          got = true;                                    // found it, stop waiting
        }
        // not ours? do nothing; the while loop tries again and reads the next frame
      }
    }

    if (got) {
      Serial.print("RPM: ");
      Serial.println(rpm);   // bench result should be 1726
    } else {
      Serial.println("No reply (timeout)");
    }

    // Print to OLED
    if (got){
      char buf[32];
      snprintf(buf, sizeof(buf), "RPM: %d", rpm);
      showText(buf);
    }
    else showText("Lost message/ Not found");
  }//200 ms catch

  static uint32_t lastWrite = 0;
  if (millis() - lastWrite >= 1000){ // 1000 ms interval
    lastWrite = millis();
    char buf2[32];
    snprintf(buf2, sizeof(buf2), "%lu, %d", millis(),rpm);
    logFile.println(buf2);
    logFile.sync();
  }//1000 ms catch

}
