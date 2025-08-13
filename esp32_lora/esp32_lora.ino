//======================================================================//

#include <SPI.h>
#include <LoRa.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include "stdint.h"

//======================================================================//

#define PIN_LORA_COPI   23
#define PIN_LORA_CIPO   19
#define PIN_LORA_SCK    18
#define PIN_LORA_CS     5
#define PIN_LORA_RST    2
#define PIN_LORA_DIO0   4

#define LORA_FREQUENCY  433E6

//======================================================================//

const char* ssid = "AnhQuyet";
const char* password = "quyetthuy030619";
const char* serverURL = "https://wsnnhom30.pythonanywhere.com/espdata/api/receive-data/";
uint16_t data1;
uint16_t data2;
uint8_t boardcast[18] = {
  0x01, 0x00, 0x00, 0x01, 0x00, 0x20, 0x00, 0x0C, 0x01, 0x2C, 
  0x18, 0x09, 0x08, 0x47, 0x61, 0x74, 0x75, 0x77
};
uint8_t session_message[6] = {
  0x03, 0x00, 0x00, 0x01, 0x00, 0x00
};
const unsigned long responseTimeout = 100; // Thời gian chờ phản hồi (ms)
int node;
//======================================================================//
// Bảng lưu trữ các cặp giá trị đã nhận
#define MAX_ENTRIES 10 // Số lượng tối đa cặp giá trị lưu trữ
uint8_t dataTable[MAX_ENTRIES][2]; // Mỗi cặp gồm 2 phần tử
uint8_t dataCount = 0; // Số lượng phần tử hiện tại trong bảng

// Hàm kiểm tra xem cặp giá trị đã tồn tại trong bảng hay chưa
bool isDuplicate(uint8_t val1, uint8_t val2) {
  for (uint8_t i = 0; i < dataCount; i++) {
    if (dataTable[i][0] == val1 && dataTable[i][1] == val2) {
      return true; // Tìm thấy cặp giá trị trùng lặp
    }
  }
  return false;
}

// Hàm thêm cặp giá trị vào bảng
void addToTable(uint8_t val1, uint8_t val2) {
  if (dataCount < MAX_ENTRIES) { // Kiểm tra nếu bảng chưa đầy
    dataTable[dataCount][0] = val1;
    dataTable[dataCount][1] = val2;
    dataCount++;
  }
}
// Hàm gửi bản tin boardcast
void sendBroadcast() {
  LoRa.beginPacket();
  LoRa.write(boardcast, sizeof(boardcast));
  LoRa.endPacket();
}

// Hàm nhận phản hồi từ các thiết bị
void receiveResponses() {
  unsigned long startTime = millis();
  while (millis() - startTime < responseTimeout) { // Lặp trong thời gian chờ
    int packetSize = LoRa.parsePacket();
    if (packetSize) {
      uint8_t receivedBytes[8];
      int index = 0;

      // Đọc dữ liệu từ gói tin
      while (LoRa.available() && index < 8) {
        receivedBytes[index++] = LoRa.read();
      }

      // Kiểm tra và lưu giá trị nếu hợp lệ
      if (index == 8 && receivedBytes[3] == 0 && receivedBytes[4] == 0) {
        uint8_t val1 = receivedBytes[1];
        uint8_t val2 = receivedBytes[2];
        if (!isDuplicate(val1, val2)) {
          addToTable(val1, val2);
        } else {
          //Serial.println("Cặp giá trị đã tồn tại, bỏ qua.");
        }
      } else {
        //Serial.println("Gói tin không hợp lệ, bỏ qua.");
      }
    }
  }
}
void sendAndReceive() {
  for (uint8_t attempt = 0; attempt < 3; attempt++) {
    //Serial.print("Lần gửi thứ ");
    //Serial.println(attempt + 1);
    sendBroadcast();     // Gửi bản tin
    receiveResponses();  // Nhận phản hồi trong 100ms
    // Nếu muốn dừng sớm khi nhận đủ dữ liệu, có thể thêm điều kiện tại đây
    // Ví dụ: if (dataCount >= MAX_ENTRIES) break;
  }
}
//======================================================================//
void setup() {
  Serial.begin (115200);
//wifi//
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    Serial.print(".");
  }
  Serial.println("Connected to WiFi");
//lora//
  while (!Serial);
   delay (1500);
   Serial.println ("LoRa Sender");
   LoRa.setPins (PIN_LORA_CS, PIN_LORA_RST, PIN_LORA_DIO0);
   LoRa.setSPIFrequency (20000000);
   LoRa.setTxPower (20);

  if (!LoRa.begin (LORA_FREQUENCY)) {
    Serial.println ("Starting LoRa failed!");
    while (1);
  }
  else {
    Serial.print ("LoRa initialized with frequency ");
    Serial.println (LORA_FREQUENCY);
  }
}

//======================================================================//
void loop() {
//pha thiết lập
  sendAndReceive();
//pha làm việc
  for(int i = 0;i<dataCount;i++){
    session_message[3] = dataTable[i][0];
    session_message[4] = dataTable[i][1];
    LoRa.beginPacket();
    LoRa.write(session_message, sizeof(session_message));
    LoRa.endPacket();
    while(1)
    {
      int packetSize = LoRa.parsePacket();
      if (packetSize) {
        uint8_t type;
        type = LoRa.read();
        if(type == 0x04){// bản tin dữ liệu
          uint8_t receivedBytes[13];
          int index = 0;
        // Đọc dữ liệu từ gói tin
          while (LoRa.available() && index < 13) {
            receivedBytes[index++] = LoRa.read();
          }

          if((receivedBytes[3] == 0) &&  (receivedBytes[4] == 0))
          {
            // Tách thành 2 biến 16 bit
            data1 = (receivedBytes[8] << 8) | receivedBytes[9]; // Ghép byte 0 và byte 1
            data2 = (receivedBytes[10] << 8) | receivedBytes[11]; // Ghép byte 2 và byte 3
            node = receivedBytes[1]+receivedBytes[2]*2;
            //Hiển thị kết quả trên Serial Monitor
            //Serial.print("Temperture: ");
            //Serial.println(data1,3);
            //Serial.print("Moisture: ");
            //Serial.println(data2,3);
            if (WiFi.status() == WL_CONNECTED) {
              HTTPClient http;
              http.begin(serverURL);
              http.addHeader("Content-Type", "application/json");

              String jsonData = "{\"node\": " + String(node) + ", \"temperature\": " + String((double)data1/1000, 1) + ", \"humidity\": " + String((double)data2/1000, 1) + "}";
              Serial.println("Sending data: " + jsonData); 
              // Gửi dữ liệu
              int httpResponseCode = http.POST(jsonData);

              if (httpResponseCode > 0) {
                //Serial.println("HTTP Request successful");
                //String response = http.getString();
                //Serial.println(response);
                //Serial.print("\n");
              } 
              else {
                //Serial.print("HTTP Request failed, error code: ");
                //Serial.println(httpResponseCode);

                //Serial.print("Error message: ");
                //Serial.println(http.errorToString(httpResponseCode));
              }
              http.end();
            }
          }
        }
        else if(type == 0x05){// bản tin endsession
          uint8_t receivedBytes[6]; 
          int index = 0;
        // Đọc dữ liệu từ gói tin
          while (LoRa.available() && index < 6) {
            receivedBytes[index++] = LoRa.read();
          }
          break;
        }
      }
    }
  }
}

