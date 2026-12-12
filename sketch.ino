#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

#define DHT_PIN 4
#define DHT_TYPE DHT22
#define LED_VERTE 2
#define LED_ROUGE 15
#define BOUTON 13

const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";
const char* MQTT_BROKER = "broker.hivemq.com";
const int MQTT_PORT = 1883;
const char* MQTT_TOPIC = "iotmonitor/daaifi-omar/temperature";

WiFiClient espClient;
PubSubClient mqtt(espClient);
DHT dht(DHT_PIN, DHT_TYPE);

bool modeTest = false;          // false = mode normal, true = mode test d'alerte
int dernierEtatBouton = HIGH;
unsigned long dernierEnvoi = 0;

void connecterWiFi() {
  Serial.print("Connexion Wi-Fi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  Serial.println("Wi-Fi connecté");
}

void connecterMQTT() {
  while (!mqtt.connected()) {
    Serial.print("Connexion MQTT");
    String clientId = "esp32-" + String(random(0, 9999));
    if (mqtt.connect(clientId.c_str())) {
      Serial.println();
      Serial.println("MQTT connecté");
    } else {
      Serial.print(" échec, code : ");
      Serial.println(mqtt.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_VERTE, OUTPUT);
  pinMode(LED_ROUGE, OUTPUT);
  pinMode(BOUTON, INPUT_PULLUP);
  dht.begin();
  connecterWiFi();
  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
}

void loop() {
  if (!mqtt.connected()) {
    connecterMQTT();
  }
  mqtt.loop();

  // Bouton : bascule entre mode normal et mode test
  int etatBouton = digitalRead(BOUTON);
  if (etatBouton == LOW && dernierEtatBouton == HIGH) {
    modeTest = !modeTest;
    Serial.println(modeTest ? "Mode : test d'alerte" : "Mode : simulation normale");
    delay(300);   // anti-rebond : ignore les rebonds du bouton
  }
  dernierEtatBouton = etatBouton;

  // Mesure toutes les 2 secondes
  if (millis() - dernierEnvoi >= 2000) {
    dernierEnvoi = millis();

    float temperature = dht.readTemperature();
    float humidite = dht.readHumidity();
    if (isnan(temperature) || isnan(humidite)) {
      Serial.println("Erreur de lecture du capteur DHT22");
      return;
    }
    if (modeTest) {
      temperature = 35.0;   // valeur forcée pour tester l'alerte
    }

    bool alerte = temperature > 30;

    // LEDs
    digitalWrite(LED_VERTE, (temperature >= 20 && temperature <= 30) ? HIGH : LOW);
    digitalWrite(LED_ROUGE, alerte ? HIGH : LOW);

    // Moniteur série
    Serial.print("Température : ");
    Serial.print(temperature);
    Serial.print(" °C | Humidité : ");
    Serial.print(humidite);
    Serial.println(" %");
    if (alerte) {
      Serial.println("ALERTE : température supérieure à 30 °C !");
    }

    // Message MQTT JSON
    String message = "{\"deviceId\":\"esp32-labo-01\",\"temperature\":" + String(temperature, 1) +
                     ",\"unit\":\"C\",\"alert\":" + (alerte ? "true" : "false") + "}";
    mqtt.publish(MQTT_TOPIC, message.c_str());
    Serial.print("Publié : ");
    Serial.println(message);
  }
}