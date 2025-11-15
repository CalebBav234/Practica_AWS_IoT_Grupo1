// Libraries for WiFi, AWS IoT, MQTT, Servo control, JSON handling, and time synchronization

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <ESP32Servo.h>
#include <ArduinoJson.h>
#include <time.h>

// ================= CONFIGURATION NAMESPACE =================
namespace Config {

   // WiFi credentials
  const char* WIFI_SSID = "FLIA BAVING";        
  const char* WIFI_PASS = "7375388MIRDZAAUZA";       

  // AWS IoT endpoint and connection details
  const char* AWS_IOT_ENDPOINT = "a4ni87v7kq10b-ats.iot.us-east-2.amazonaws.com"; 
  const int AWS_IOT_PORT = 8883;
  const char* THING_NAME = "esp32-color-shadow";     
  const char* CLIENT_ID = "esp32-color-shadow-CALEB-BAVING";  

  // Pin assignments
  namespace Pins {
    const int S0 = 4;
    const int S1 = 5;
    const int S2 = 18;
    const int S3 = 19;
    const int OUT = 21;
    const int SERVO = 13;
  }

  // Servo target angles for each color
  namespace ServoPos {
    const int RED = 0;
    const int GREEN = 90;
    const int BLUE = 180;
    const int CENTER = 90;
  }

  // Timing settings
  const unsigned long COLOR_READ_DELAY = 100;
  const unsigned long SERVO_MOVE_DELAY = 1000;

  // NTP (time sync) configuration
  const char* NTP_SERVER = "pool.ntp.org";
  const long GMT_OFFSET_SEC = -5 * 3600;
  const int DAYLIGHT_OFFSET_SEC = 0;
}

// AWS Root CA Certificate
const char AMAZON_ROOT_CA1[] PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
//Your CA1 Certificate Here
-----END CERTIFICATE-----
)EOF";

// Device Certificate
const char DEVICE_CERT[] PROGMEM = R"KEY(
-----BEGIN CERTIFICATE-----
//Your Device Certificate Here
-----END CERTIFICATE-----
)KEY";


// Device Private Key
const char DEVICE_PRIVATE_KEY[] PROGMEM = R"KEY(
-----BEGIN RSA PRIVATE KEY-----
//Your Private Key Here
-----END RSA PRIVATE KEY-----
)KEY";

// Secure WiFi and MQTT client objects
WiFiClientSecure net;
PubSubClient client(net);
Servo servo;

// ================= COLOR SENSOR CLASS =================
class TCS3200Sensor {
public:
  struct RGBColor { uint8_t r,g,b; };

  TCS3200Sensor(int s0,int s1,int s2,int s3,int outPin)
      : _s0(s0), _s1(s1), _s2(s2), _s3(s3), _out(outPin) {}

  // Initialize sensor pin modes and frequency scaling
  bool begin() {
    pinMode(_s0, OUTPUT); pinMode(_s1, OUTPUT);
    pinMode(_s2, OUTPUT); pinMode(_s3, OUTPUT);
    pinMode(_out, INPUT);
    digitalWrite(_s0,HIGH); digitalWrite(_s1,LOW);
    Serial.println("TCS3200 ready");
    return true;
  }

  // Read and normalize RGB data
  RGBColor readColor() {
    int r = readRed(), g = readGreen(), b = readBlue();
    return normalize(r,g,b);
  }

private:
  int _s0,_s1,_s2,_s3,_out;

  // Raw color filtering functions
  int readRed()   { digitalWrite(_s2,LOW); digitalWrite(_s3,LOW); delay(Config::COLOR_READ_DELAY); return pulseIn(_out, LOW); }
  int readGreen() { digitalWrite(_s2,HIGH); digitalWrite(_s3,HIGH); delay(Config::COLOR_READ_DELAY); return pulseIn(_out, LOW); }
  int readBlue()  { digitalWrite(_s2,LOW); digitalWrite(_s3,HIGH); delay(Config::COLOR_READ_DELAY); return pulseIn(_out, LOW); }

  // Normalize values (invert scale and fit inside 0–255)
  RGBColor normalize(int r,int g,int b) {
    int maxVal = max(max(r,g),b); if(maxVal==0) maxVal=1;
    RGBColor c;
    c.r = constrain(map(r,0,maxVal,255,0),0,255);
    c.g = constrain(map(g,0,maxVal,255,0),0,255);
    c.b = constrain(map(b,0,maxVal,255,0),0,255);
    Serial.printf("Sensor RGB: (%d,%d,%d)\n", c.r,c.g,c.b);
    return c;
  }
};

// ================= SERVO CONTROLLER CLASS =================
class ServoController {
public:
  explicit ServoController(Servo& s): _servo(s), _lastAngle(Config::ServoPos::CENTER) {}
  bool begin() { _servo.attach(Config::Pins::SERVO); moveTo(Config::ServoPos::CENTER); Serial.println("Servo ready"); return true; }

  // Move servo based on color name
  void moveToColor(const String& color) {
    int angle = Config::ServoPos::CENTER;
    if(color=="RED") angle = Config::ServoPos::RED;
    else if(color=="GREEN") angle = Config::ServoPos::GREEN;
    else if(color=="BLUE") angle = Config::ServoPos::BLUE;
    int moved = angle - _lastAngle;
    moveTo(angle);
    Serial.printf("Servo moved %d degrees to %s (position: %d°)\n", moved, color.c_str(), angle);
    _lastAngle = angle;
  }
private:
  Servo& _servo;
  int _lastAngle;
  // Move and delay to allow servo to reach target
  void moveTo(int angle) { _servo.write(constrain(angle,0,180)); delay(Config::SERVO_MOVE_DELAY); }
};

// Instantiate sensor + controller
TCS3200Sensor colorSensor(Config::Pins::S0, Config::Pins::S1, Config::Pins::S2, Config::Pins::S3, Config::Pins::OUT);
ServoController servoController(servo);

// MQTT topics for AWS IoT shadow
String updateTopic = String("$aws/things/") + Config::THING_NAME + "/shadow/update";
String deltaTopic  = String("$aws/things/") + Config::THING_NAME + "/shadow/update/delta";

unsigned long commandCounter = 0;

// ================= AWS SHADOW REPORTING =================
void publishShadowReport(const String& color){
  auto c = colorSensor.readColor();

  StaticJsonDocument<256> doc;
  JsonObject state = doc.createNestedObject("state");
  JsonObject reported = state.createNestedObject("reported");

  // Report sensor RGB values
  reported["r"] = c.r;
  reported["g"] = c.g;
  reported["b"] = c.b;

  // Null means "no desired command pending"
  reported["color"] = nullptr;
  reported["command_id"] = commandCounter;

    // Determine dominant color
  if(c.r>=c.g && c.r>=c.b) reported["dominant_color"] = "RED";
  else if(c.g>=c.r && c.g>=c.b) reported["dominant_color"] = "GREEN";
  else reported["dominant_color"] = "BLUE";

  char buf[256]; serializeJson(doc, buf);
  Serial.print("Publishing reported state: "); Serial.println(buf);
  client.publish(updateTopic.c_str(), buf);
}

// Clear desired state so repeated commands trigger again
void clearDesiredState(){
  StaticJsonDocument<128> doc;
  JsonObject state = doc.createNestedObject("state");
  JsonObject desired = state.createNestedObject("desired");
  desired["color"] = nullptr;

  char buf[128]; serializeJson(doc, buf);
  Serial.print("Clearing desired state: "); Serial.println(buf);
  client.publish(updateTopic.c_str(), buf);
}

// ================= MQTT CALLBACK =================
void callback(char* topic, byte* payload, unsigned int length){
  Serial.println("AWS IoT message received");
  Serial.print("Topic: ");
  Serial.print(topic);
  Serial.print("\nPayload: ");
  
  for(int i=0; i<length; i++){
    Serial.print((char)payload[i]);
  }
  Serial.println("\n");

  if(String(topic)==deltaTopic){
    StaticJsonDocument<256> doc;
    DeserializationError err = deserializeJson(doc,payload,length);
    if(err){ 
      Serial.print("JSON parse error: "); 
      Serial.println(err.c_str()); 
      return; 
    }

    if(doc["state"]["color"]){
      commandCounter++;
      String desiredColor = doc["state"]["color"].as<String>();
      Serial.printf("Command #%lu: Set color to %s\n\n", commandCounter, desiredColor.c_str());

      Serial.println("Step 1: Moving servo...");
      servoController.moveToColor(desiredColor);
      Serial.println("Servo positioned\n");
      
      Serial.println("Step 2: Reading color sensor...");
      publishShadowReport(desiredColor);
      Serial.println("Color data published to AWS IoT\n");
      
      Serial.println("Step 3: Clearing desired state to enable duplicate commands...");
      clearDesiredState();
      Serial.println("Desired state cleared (ready for next command)\n");
      
      Serial.println("═══════════════════════════════════════════");
      Serial.printf("Ready for command #%lu (duplicate colors will work!)\n\n", commandCounter + 1);
    }
  }
}

// ================= WIFI CONNECTION =================
void connectToWiFi() {
  Serial.println("\nConnecting to WiFi");
  Serial.print("SSID: ");
  Serial.println(Config::WIFI_SSID);
  
  WiFi.mode(WIFI_STA);
  WiFi.begin(Config::WIFI_SSID, Config::WIFI_PASS);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    attempts++;
  }

  if(WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi Connected!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
    Serial.print("Signal Strength (RSSI): ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
  } else {
    Serial.println("\nWiFi Connection Failed!");
    Serial.println("Retrying in 5 seconds...");
    delay(5000);
    ESP.restart();
  }
}

// ================= NTP TIME SYNC =================
void syncTime() {
  Serial.println("\nSynchronizing Time");
  configTime(Config::GMT_OFFSET_SEC, Config::DAYLIGHT_OFFSET_SEC, Config::NTP_SERVER);
  
  Serial.print("Waiting for NTP time sync");
  time_t now = time(nullptr);
  int attempts = 0;
  while (now < 8 * 3600 * 2 && attempts < 30) {
    delay(500);
    Serial.print(".");
    now = time(nullptr);
    attempts++;
  }
  
  Serial.println();
  if(now >= 8 * 3600 * 2) {
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);
    Serial.print("Current time: ");
    Serial.println(asctime(&timeinfo));
  } else {
    Serial.println("Time sync failed! Certificate validation may fail.");
  }
}

// ================= AWS CONNECTION =================
void connectToAWS() {
  Serial.println("\nConnecting to AWS IoT");
  
  net.setCACert(AMAZON_ROOT_CA1);
  net.setCertificate(DEVICE_CERT);
  net.setPrivateKey(DEVICE_PRIVATE_KEY);

  client.setServer(Config::AWS_IOT_ENDPOINT, Config::AWS_IOT_PORT);
  client.setCallback(callback);
  client.setKeepAlive(60);
  client.setSocketTimeout(30);

  Serial.print("Connecting to AWS IoT endpoint: ");
  Serial.println(Config::AWS_IOT_ENDPOINT);
  Serial.print("Client ID: ");
  Serial.println(Config::CLIENT_ID);

  int attempts = 0;
  while (!client.connected() && attempts < 5) {
    Serial.print("Attempt ");
    Serial.print(attempts + 1);
    Serial.print("/5... ");
    
    if (client.connect(Config::CLIENT_ID)) {
      Serial.println("Connected to AWS IoT!");
      
      Serial.print("Subscribing to delta topic: ");
      Serial.println(deltaTopic);
      
      if(client.subscribe(deltaTopic.c_str())) {
        Serial.println("Subscribed successfully!");
      } else {
        Serial.println("Subscription failed!");
      }
      
      Serial.println("Ready and waiting for color commands from AWS IoT...");
      
    } else {
      Serial.print("Failed, rc=");
      Serial.print(client.state());
      Serial.println(" (retrying in 5s)");
      delay(5000);
    }
    attempts++;
  }

  if(!client.connected()) {
    Serial.println("\nCould not connect to AWS IoT after 5 attempts");
    Serial.println("Check your certificates and endpoint configuration");
  }
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);
  delay(1000);
  
  Serial.println("\n\n");
  Serial.println("ESP32 Color Sensor with AWS IoT Core");
  Serial.println();

  Serial.println("=== Initializing Hardware ===");
  if(colorSensor.begin()) {
    Serial.println("✓ Color sensor initialized");
  } else {
    Serial.println("✗ Color sensor initialization failed");
  }

  if(servoController.begin()) {
    Serial.println("✓ Servo initialized");
  } else {
    Serial.println("✗ Servo initialization failed");
  }

  connectToWiFi();
  syncTime();
  connectToAWS();
  Serial.println("System ready — waiting for Alexa/AWS color commands");
}

// ================= MAIN LOOP =================
void loop() {

  // Auto-reconnect WiFi if needed
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi disconnected! Reconnecting...");
    connectToWiFi();
  }

  // Auto-reconnect MQTT if disconnected
  if (!client.connected()) {
    Serial.println("MQTT disconnected! Reconnecting...");
    connectToAWS();
  }

  // MQTT loop processing
  client.loop();

  delay(100);
}

