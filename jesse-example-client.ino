#include <WiFi.h>
#include <WiFiAP.h>
#include <WiFiClient.h>
#include <WiFiGeneric.h>
#include <WiFiMulti.h>
#include <WiFiScan.h>
#include <WiFiServer.h>
#include <WiFiSTA.h>
#include <WiFiType.h>
#include <WiFiUdp.h>
#include <esp_now.h>
#include <esp_attr.h>


uint8_t broadcastAddress[] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF}; 
#define MAX_MESSAGE 4
#define MAGIC_MESSAGE (0xDEADBEEF)
unsigned char in_message[MAX_MESSAGE];
unsigned char out_message[MAX_MESSAGE];
#define NUM_RETRIES  3
#define ACK_TIMEOUT_MS 5
static bool ack_received = 0;
enum message_type_e {
    ACK,
    NACK,
    /* Add new message types at the end */
};

#define LED_BUILTIN 23
#define BUTTON_PIN 21

int loop_iter = 0; // to avoid spurious transmit on boot
int iter = 0; // to properly toggle LED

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

static void wifi_init()
{
  WiFi.mode(WIFI_STA);
  Serial.println(WiFi.macAddress());
  WiFi.setTxPower(WIFI_POWER_MINUS_1dBm); //Minimum WiFi RF power output ~ 120mA
  Serial.println("wifi_init done\n");
}

#if 0
void IRAM_ATTR OnDataRecv(const uint8_t * mac_addr, const uint8_t *incomingData, int len) {
  char macStr[18];
  snprintf(macStr, sizeof(macStr), "%02x:%02x:%02x:%02x:%02x:%02x",
           mac_addr[5], mac_addr[4], mac_addr[3], mac_addr[2], mac_addr[1], mac_addr[0]);
  Serial.printf("Received from %s: ", macStr);
  dump_message(incomingData, len);
  uint32_t message_type = (uint32_t)*incomingData;
  if (MAGIC_MESSAGE == message_type) {
    ack_received = true;
  }

  uint32_t tmp = *(uint32_t*)incoming_data;
  if (MAGIC_MESSAGE == tmp) {
      Serial.printf("Match: expected %x, received %x, sending ACK\n", MAGIC_MESSAGE, tmp);
      if ((loop_iter % 2) == 0) {
        digitalWrite(LED_BUILTIN, LOW);
      } else {
        digitalWrite(LED_BUILTIN, HIGH);
      }
      ack_received = true;

  } else {
      Serial.printf("Mismatch: expected %x, received %x\n", MAGIC_MESSAGE, tmp);
  }
}
#else
//typedef void (*esp_now_recv_cb_t)(const esp_now_recv_info_t *, const uint8_t *, int)
//typedef struct esp_now_recv_info esp_now_recv_info_t;
void OnDataRecv (const esp_now_recv_info_t *pktInfo, const uint8_t *incomingData, int len)
{
  char macStr[18];
  snprintf(macStr, sizeof(macStr), "%02x:%02x:%02x:%02x:%02x:%02x",
           pktInfo->src_addr[0], pktInfo->src_addr[1], pktInfo->src_addr[2], pktInfo->src_addr[3], pktInfo->src_addr[4], pktInfo->src_addr[5]);
  Serial.printf("Received from %s: ", macStr);
  dump_message(incomingData, len);

  unsigned char message_type = (unsigned char)*incomingData;
  if (ACK == message_type) {
    ack_received = true;
  }

  uint32_t tmp = *(uint32_t*)incomingData;
  if (MAGIC_MESSAGE == tmp) {
      Serial.printf("Match: expected %x, received %x\n", MAGIC_MESSAGE, tmp);
      if ((iter % 2) == 0) {
        digitalWrite(LED_BUILTIN, LOW);
      } else {
        digitalWrite(LED_BUILTIN, HIGH);
      }
    } else {
      Serial.printf("Mismatch: expected %x, received %x\n", MAGIC_MESSAGE, tmp);
  }
  iter++;
}
#endif

static void wireless_link_init()
{
  wifi_init();
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }
  Serial.println("ESP-NOW initialized");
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

static void transmit_with_retries(void)
{
  int i;
  unsigned long start_time = 0;
  ack_received = false;
  uint32_t tmp = MAGIC_MESSAGE;
  memcpy(&(out_message[0]), &tmp, MAX_MESSAGE);
  for (i = 0; i < NUM_RETRIES && !ack_received; i++ ) {
    Serial.println("Sending: ");
    dump_message(out_message, MAX_MESSAGE);
    esp_now_send(broadcastAddress, (uint8_t*)out_message, MAX_MESSAGE);
    start_time = millis();
    while (millis() < start_time + ACK_TIMEOUT_MS) {
      if (true == ack_received)
        break;
    }
  }
}

static void button_depressed_logic (void) {
  //uint8_t len;
  transmit_with_retries();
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
  wireless_link_init();

}

void loop() {
  // put your main code here, to run repeatedly:
  //digitalWrite(LED_BUILTIN, HIGH); // Turn the LED ON
  //delay(1000);                     // Wait for 1 second
  //digitalWrite(LED_BUILTIN, LOW);  // Turn the LED OFF
  //delay(1000);  

  currentState = digitalRead(BUTTON_PIN);
  if (lastState == HIGH && currentState == LOW) {
    Serial.println("The button is pressed");
    //digitalWrite(LED_BUILTIN, HIGH);
  } else if (lastState == LOW && currentState == HIGH) {
    if (loop_iter > 0) {
        Serial.println("The button is released");
        //digitalWrite(LED_BUILTIN, LOW);
        button_depressed_logic(); 
    }
  }
  // save the the last state
  lastState = currentState;
  loop_iter++;
 
}
