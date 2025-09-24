#include <esp_now.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <ESPmDNS.h>
#include <Update.h>
//#include <WebOTA.h>
//#include <WiFiManager.h>
//#include <DNSServer.h>
//#include <WebServer.h>
#include <esp_attr.h>
#include <Preferences.h>
Preferences prefs;

uint8_t broadcastAddress[] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF}; 
#define MAX_MESSAGE 4
#define MAGIC_MESSAGE (0xDEADBEEF)
unsigned char in_message[MAX_MESSAGE];
unsigned char out_message[MAX_MESSAGE];
#define NUM_RETRIES  3
#define ACK_TIMEOUT_MS 5
static bool ack_received = 0;
//enum message_type_e {
//    ACK,
//    NACK,
//    /* Add new message types at the end */
//};

int iter = 0;

#define LED_BUILTIN 23
#define BUTTON_PIN 21

int lastState = LOW;  // the previous state from the input pin
int currentState;     // the current reading from the input pin

static void dump_message(const uint8_t *pData, int len)
{
  int i;
  for (i=0; i<len; i++) {
    Serial.printf("%02X ", pData[i]);   
  }
  Serial.printf("\n");
}

static void send_ack()
{
  uint32_t tmp = MAGIC_MESSAGE;
  memcpy(&(out_message[0]), &tmp, MAX_MESSAGE);
  Serial.printf("Sending: ");
  dump_message(out_message, MAX_MESSAGE);
  esp_now_send(broadcastAddress, (uint8_t*)out_message, MAX_MESSAGE);
}

void OnDataRecv (const esp_now_recv_info_t *pktInfo, const uint8_t *incomingData, int len)
{
 char macStr[18];
  
 snprintf(macStr, sizeof(macStr), "%02x:%02x:%02x:%02x:%02x:%02x",
           pktInfo->src_addr[5], pktInfo->src_addr[4], pktInfo->src_addr[3], pktInfo->src_addr[2], pktInfo->src_addr[1], pktInfo->src_addr[0]);
 Serial.printf("Received from %s: ", macStr);
    
  // Dump incoming data
  dump_message(incomingData, len);

  uint32_t tmp = *(uint32_t*)incomingData;
  if (MAGIC_MESSAGE == tmp) {
      Serial.printf("Match: expected %x, received %x, sending ACK\n", MAGIC_MESSAGE, tmp);
      if ((iter % 2) == 0) {
        digitalWrite(LED_BUILTIN, LOW);
      } else {
        digitalWrite(LED_BUILTIN, HIGH);
      }
      send_ack();
    } else {
      Serial.printf("Mismatch: expected %x, received %x\n", MAGIC_MESSAGE, tmp);
  }
  iter++;
}


void setup() {
  // put your setup code here, to run once:
  Serial.begin(115200);
  while (!Serial) {
    delay(10); // wait for serial port to connect. Needed for native USB port only
  }
  Serial.println("setup");


  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

    //Set the WiFi to station Mode
  WiFi.mode(WIFI_STA);
  Serial.println(WiFi.macAddress());
  WiFi.setTxPower(WIFI_POWER_MINUS_1dBm); //Minimum WiFi RF power output ~ 120mA
  //Initialize ESP-NOW
  if(esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
    //FUTURE_UPDATE: here we can have special screen on touchscreen to say WiFi error
  }
  esp_now_peer_info_t peerInfo;
  memset(&peerInfo, 0, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = 0;
  peerInfo.encrypt = false;
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Failed to add peer");
    return;
  } 
  Serial.println("Peer added successfully"); 
  esp_now_register_recv_cb(OnDataRecv);
  Serial.println("ESP-NOW should be up and running\n");


}

void loop() {
  // put your main code here, to run repeatedly:
  //digitalWrite(LED_BUILTIN, HIGH); // Turn the LED ON
  //delay(1000);                     // Wait for 1 second
  //digitalWrite(LED_BUILTIN, LOW);  // Turn the LED OFF
  //delay(1000);  

  currentState = digitalRead(BUTTON_PIN);
  if (lastState == HIGH && currentState == LOW) {
    //Serial.println("The button is pressed");
    digitalWrite(LED_BUILTIN, HIGH);
  } else if (lastState == LOW && currentState == HIGH) {
    //Serial.println("The button is released");
    digitalWrite(LED_BUILTIN, LOW);
  }
  // save the the last state
  lastState = currentState;
 
}
