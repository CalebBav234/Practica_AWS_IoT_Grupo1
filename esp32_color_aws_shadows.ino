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
MIIDQTCCAimgAwIBAgITBmyfz5m/jAo54vB4ikPmljZbyjANBgkqhkiG9w0BAQsF
ADA5MQswCQYDVQQGEwJVUzEPMA0GA1UEChMGQW1hem9uMRkwFwYDVQQDExBBbWF6
b24gUm9vdCBDQSAxMB4XDTE1MDUyNjAwMDAwMFoXDTM4MDExNzAwMDAwMFowOTEL
MAkGA1UEBhMCVVMxDzANBgNVBAoTBkFtYXpvbjEZMBcGA1UEAxMQQW1hem9uIFJv
b3QgQ0EgMTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBALJ4gHHKeNXj
ca9HgFB0fW7Y14h29Jlo91ghYPl0hAEvrAIthtOgQ3pOsqTQNroBvo3bSMgHFzZM
9O6II8c+6zf1tRn4SWiw3te5djgdYZ6k/oI2peVKVuRF4fn9tBb6dNqcmzU5L/qw
IFAGbHrQgLKm+a/sRxmPUDgH3KKHOVj4utWp+UhnMJbulHheb4mjUcAwhmahRWa6
VOujw5H5SNz/0egwLX0tdHA114gk957EWW67c4cX8jJGKLhD+rcdqsq08p8kDi1L
93FcXmn/6pUCyziKrlA4b9v7LWIbxcceVOF34GfID5yHI9Y/QCB/IIDEgEw+OyQm
jgSubJrIqg0CAwEAAaNCMEAwDwYDVR0TAQH/BAUwAwEB/zAOBgNVHQ8BAf8EBAMC
AYYwHQYDVR0OBBYEFIQYzIU07LwMlJQuCFmcx7IQTgoIMA0GCSqGSIb3DQEBCwUA
A4IBAQCY8jdaQZChGsV2USggNiMOruYou6r4lK5IpDB/G/wkjUu0yKGX9rbxenDI
U5PMCCjjmCXPI6T53iHTfIUJrU6adTrCC2qJeHZERxhlbI1Bjjt/msv0tadQ1wUs
N+gDS63pYaACbvXy8MWy7Vu33PqUXHeeE6V/Uq2V8viTO96LXFvKWlJbYK8U90vv
o/ufQJVtMVT8QtPHRh8jrdkPSHCa2XV4cdFyQzR1bldZwgJcJmApzyMZFo6IQ6XU
5MsI+yMRQ+hDKXJioaldXgjUkK642M4UwtBV8ob2xJNDd2ZhwLnoQdeXeGADbkpy
rqXRfboQnoZsG4q5WTP468SQvvG5
-----END CERTIFICATE-----
)EOF";

// Device Certificate
const char DEVICE_CERT[] PROGMEM = R"KEY(
-----BEGIN CERTIFICATE-----
MIIDWTCCAkGgAwIBAgIUd4pztSyU9zDw9CnZqia03LUmD8MwDQYJKoZIhvcNAQEL
BQAwTTFLMEkGA1UECwxCQW1hem9uIFdlYiBTZXJ2aWNlcyBPPUFtYXpvbi5jb20g
SW5jLiBMPVNlYXR0bGUgU1Q9V2FzaGluZ3RvbiBDPVVTMB4XDTI1MTEwNzE1NDUx
M1oXDTQ5MTIzMTIzNTk1OVowHjEcMBoGA1UEAwwTQVdTIElvVCBDZXJ0aWZpY2F0
ZTCCASIwDQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBALcCAbAHaQRHVrsyF240
BOuZ4TFs0M65e01j7G1iygR1M7izEVHKhgF+7up7pVgNh5rAoHyOuKNJ9H9EmddT
8FcZaFvW8Fh2857AC+FxmjViu+o3iIwrRnaquQgkGP04CFqmxOP8S6rKvbtdt4N6
DzSSxP9acNLbKOdXTCIqDkeXKmCtyLUS8ic4YTry3ilTKHOGYBWUgu0HtjaPFmx1
l/jTmJAs+4E2BI1touEapd2IlqD9785WCr4wbrtjk+b1xwaIiUKKK6QSi8J3II4s
9VXkjeRf8sB13A5BznqBHYyKIMd+oh5Hk3P0EDSNh3dQsif4Y8D3CrHD3OAWBltw
Zh8CAwEAAaNgMF4wHwYDVR0jBBgwFoAU+tMnlb4BpsxIY0pYbiLi1g+yrXkwHQYD
VR0OBBYEFCjL+pfCaFgsd4pwi7E4MoxQWD8/MAwGA1UdEwEB/wQCMAAwDgYDVR0P
AQH/BAQDAgeAMA0GCSqGSIb3DQEBCwUAA4IBAQBoV+LLrZ9kQWSCjlHzArvF+kD0
crbfkMit07nkUM6Gj58+MsK5GHFKskqjVKRpJQj3FCEEit+KPTEA00hReow/pbju
/R/YDaM5fl7B+QLa6PZP4c0fpxRZpuzfeM9sfqrlkYcSRZFjvlPDCps8l8YZHNig
YBwnkjKEL7KG1q7G6Mo0brCqRUtH2VdrJjJMdzj6043DF3yDhJ0J3Ys257tYFvfc
3EORbDP1lLtSJ6MXAYdA8xmf7szdzk45QyY/1V7EdFTGGLZAX8v2NFm9FnwUVs8Z
yQTrnCe3/bOiTc1DRsR55pcJnBDJc+DOm6+yOWmtge8jbV5JhFmf8ye++Xvr
-----END CERTIFICATE-----
)KEY";


// Device Private Key
const char DEVICE_PRIVATE_KEY[] PROGMEM = R"KEY(
-----BEGIN RSA PRIVATE KEY-----
MIIEpQIBAAKCAQEAtwIBsAdpBEdWuzIXbjQE65nhMWzQzrl7TWPsbWLKBHUzuLMR
UcqGAX7u6nulWA2HmsCgfI64o0n0f0SZ11PwVxloW9bwWHbznsAL4XGaNWK76jeI
jCtGdqq5CCQY/TgIWqbE4/xLqsq9u123g3oPNJLE/1pw0tso51dMIioOR5cqYK3I
tRLyJzhhOvLeKVMoc4ZgFZSC7Qe2No8WbHWX+NOYkCz7gTYEjW2i4Rql3YiWoP3v
zlYKvjBuu2OT5vXHBoiJQoorpBKLwncgjiz1VeSN5F/ywHXcDkHOeoEdjIogx36i
HkeTc/QQNI2Hd1CyJ/hjwPcKscPc4BYGW3BmHwIDAQABAoIBAQCXQ3BTp/xUTgbR
GVkmfJaoifsJWDDK/aJ92B6+Vw41Ww5SFqg1G5lhuSIO6/5BZoV0Es1Txr+0L9eI
LhKeWUHpLBYG+wSTilZZG9F2GOjmQWKi+B3EBazrPrdLlFKXUe4Nx5QsAQgl9geW
y6J4aLYStVFg4scocX9An/ZMssg0wMWqAC9tZTKf8uHZY4ve5sI3gevUKPiHk0Uu
eMpqint0vE4amS4Rud4hMrDdXNEMQmrc4SENGVj3io9dUuYFjRjXMP+4ApVea+Iy
34GgKcYpGCvK3UKykDoK2nIEnVJ4rWCkrd4GOdEbnOAzIop6OKDeIUvJ4FAvW6FB
ppTEb4r5AoGBAOmf3v0TfoYsnQiz3CrMS82bS7rM+YONveL5UAp4qkXEbS9lZOes
5HjE0Q8bC1HozVQUKylnWIRMhI5/KI4gtFGYWGxA/KAWg2F+4vKExst/bjT/CH17
2kobMAoV+WtCaUkFTbqCSDplwXA//Hvp5L1Q99RPaOPRYdmqzx7Jbh1NAoGBAMiJ
Fuzze3WP/eDLYarLCojtFroRZdnZrpaaDzE3AdXAH7dQ3dxmLjmW8CG6DrYuBaB+
8EPohaMPaC1YLIHtgRA8rMeR/tQ/XMsBD/4d/PeLeCcxYI/0zj+TZ4eS/AtRKBAC
4wqXJQfxI1F/8g55ZIM6qYl88cA/0wVyZzbDVQsbAoGBAM8wKikVBctme2nBYMtP
3RYd2H500/+YT8OgSRzQQGmZNx+mc2OHECQOoD0eRd7BcH9VV6Xjcjv6REC/gq7x
UBlg22I+DAzJioCHcCuWF1tXytwTJWtr0H6SN/tp24YFIqxQmMuESRwJLBEpnfgi
yOogiXlvZ11LTtUkR4VNLGutAoGBAJBJIvemUKRL0E1XyJQMty3B+OIz9maCm328
p0Wv4GAddjR9uMQFuSiyk2CQ8FjgUCgkbVdPDChAw6IsmQl7C6vVHDQTtZidZnSh
9RHQHd02umLowiOR7nwL4SfI+BRkdkDe8uEB0yEdvV28gzsq2MkbAjTsczzyLzDy
GZVrgdsVAoGAeEZ9FQKFN+rBY0eS96BuTyeeZtr8GdI1rlD4y0DNGo/bh4Yva45D
k/YaoBHI6ZCbUd2Rtr7jbhyWmbX2NfTiYI3dL+9ctBEcz9okxjKdKB8OEdQg5YDK
wcK0duEqJT1vsXuPkfqFMQskWyjW+aMGMwbBqqlGvOr7wqYY2lEwMDs=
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

