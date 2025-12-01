#include <Arduino.h>
#include "SIM7600G.h"

HardwareSerial SerialAT(2);

String broker_ip = "123456789";
int broker_port = 1883;
bool gps_state = false;
bool ready = false;
bool sim_ready = true;

unsigned long startTime = 0;

float prev_lat = 0.0;
float prev_lon = 0.0;
float last_valid_speed = 0.0;
unsigned long prev_time = 0;

float calculateDistance(float lat1, float lon1, float lat2, float lon2) {
  const float R = 6371000;
  float dLat = radians(lat2 - lat1);
  float dLon = radians(lon2 - lon1);
  lat1 = radians(lat1);
  lat2 = radians(lat2);

  float a = sin(dLat / 2) * sin(dLat / 2) +
            sin(dLon / 2) * sin(dLon / 2) * cos(lat1) * cos(lat2);
  float c = 2 * atan2(sqrt(a), sqrt(1 - a));
  float d = R * c;
  return d;
}


String sendAT(String command, String expected = "")
{
  SerialAT.print(command + "\r");

  String response = "";
  bool ok_status = false;
  bool error_status = false;
  bool accept_response = false;
  startTime = millis();
  while (SerialAT.available() || (!ok_status && !error_status) && millis() - startTime < 120000)
  {
    String temp = SerialAT.readStringUntil('\n');
    temp.trim();
    Serial.println(temp);

    response += temp;

    if (expected.length() > 0 && temp.indexOf(expected) != -1)
    {
      response = temp;
      ok_status = true;
    }

    if (temp.indexOf(command) != -1)
    {
      accept_response = true;
    }

    if ((temp.indexOf("OK") != -1 && accept_response))
    {
      ok_status = true;
    }
    else if (temp.indexOf("ERROR") != -1 && accept_response)
    {
      error_status = true;
    }
    else if (temp.indexOf("RDY") != -1)
    {
      response = "";
      ready = true;
      ok_status = true;
    }
    else if (response.indexOf("+CME ERROR: SIM not inserted") != -1)
    {
      sim_ready = false;
    }

    response += "\n";
  }

  if (millis() - startTime > 120000)
  {
    SerialAT.print("AT+CFUN=6\r");
    ready = false;
    while (!ready)
    {
      while (SerialAT.available())
      {
        String temp = SerialAT.readStringUntil('\n');
        temp.trim();
        Serial.println(temp);
        if (temp.indexOf("RDY") != -1)
        {
          response = "";
          ready = true;
        }
      }
    }
    delay(500);
  }

  return response;
}

void beginGPS()
{
  int mode = 1;
  String _mode[] = {"", "1", "2", "3"};
  String check = sendAT("AT+CGPS?");
  if (check.indexOf("+CGPS: 0") != -1)
  {
    Serial.println("GPS Disabled");
    Serial.println("Starting GPS...");
    sendAT("AT+CGPS=1," + _mode[mode]);
  }
  else if (check.indexOf("+CGPS: 1,1") != -1)
  {
    Serial.println("GPS Enabled");
    gps_state = true;
  }
}

void SIM7600Gbegin()
{
  Serial.println("Starting SIM7600");
  startTime = millis();
  Serial.println("Start time : " + String(startTime));
  SerialAT.begin(115200);

  if (!sim_ready)
  {
    return;
  }

  clearScreen();
  println("GPS TRACKER");
  println("FOR DOWN SYNDROME");
  for (int i = 0; i < 21; i++)
  {
    print("=");
  }
  print("\n");
  println("SIM7600G");

  sendAT("ATI");

  sendAT("AT+CMEE=2");

  unsigned long endTime = millis() - startTime;
  float duration = endTime / 1000;
  Serial.print("Ready status : ");
  Serial.println(ready ? "Ready" : "Failure");
  println("Duration : " + String(duration) + " Second");
  Serial.println("=== End of SIM7600 Initialization ===");
}

String splitString(String input, char delimiter, int index = 0)
{
  input.trim();
  String result;
  int prev_delimiter_index = 0;
  int temp_index = 0;

  for (int i = 0; i < input.length(); i++)
  {
    if (input[i] == delimiter)
    {
      if (temp_index == index)
      {
        if (prev_delimiter_index == 0)
        {
          result = input.substring(prev_delimiter_index, i);
        }
        else
        {
          result = input.substring(prev_delimiter_index + 1, i);
        }
      }
      temp_index++;
      prev_delimiter_index = i;
    }
  }

  if (result.isEmpty())
  {
    result = input.substring(prev_delimiter_index + 1, input.length());
  }

  return result;
}

gpsReading getGPS()
{
  gpsReading gps;
  if (!gps_state)
  {
    beginGPS();
  }

  String gps_data = sendAT("AT+CGPSINFO");
  bool complete = false;

  gps_data.replace("AT+CGPSINFO", "");
  gps_data.replace("+CGPSINFO: ", "");
  gps_data.replace("OK", "");
  gps_data.trim();

  String _data = splitString(gps_data, '\n', 1);

  String lat = splitString(_data, ',');
  String lon = splitString(_data, ',', 2);

  bool latValid = lat.length() >= 7 && lat.indexOf('.') != -1;
  bool lonValid = lon.length() >= 7 && lon.indexOf('.') != -1;

  gps.isFixed = latValid && lonValid;

  if (!gps.isFixed) {
    String saved = getData("gps.txt");
    gps.latitude  = splitString(saved, ',', 0);
    gps.longitude = splitString(saved, ',', 1);
    gps.speed = last_valid_speed;
    gps.timestamp = "00-00-0000 00:00:00";
    return gps;
  }

  String NS = splitString(_data, ',', 1);
  String startLat;
  if (NS.indexOf("S") != -1)
  {
    startLat = "-";
  }
  else if (NS.indexOf("N") != -1)
  {
    startLat = "+";
  }

  String lat_deg = lat.substring(0, 1);
  lat_deg.replace("0", "");
  String lat_min = lat.substring(1);
  lat_min.replace(".", "");
  float lat_min_dec = lat_min.toInt() / 6;
  String lat_min_5dec = String(lat_min_dec).substring(0, 5);

  String lon_deg = lon.substring(0, 3);
  String lon_min = lon.substring(3);
  lon_min.replace(".", "");
  float lon_min_dec = lon_min.toInt() / 6;
  String lon_min_5dec = String(lon_min_dec).substring(0, 5);

  
  lat_min_5dec.replace(".", "");
  lon_min_5dec.replace(".", "");

  gps.latitude = startLat + lat_deg + "." + lat_min_5dec;
  gps.longitude = lon_deg + "." + lon_min_5dec;

  String data = gps.latitude + "," + gps.longitude;
  saveData(data, "gps.txt");

  String speedStr = splitString(_data, ',', 6);
  float speed_knot = speedStr.toFloat();
  float gps_speed_mps = speed_knot * 0.514444;

  float lat_float = gps.latitude.toFloat();
  float lon_float = gps.longitude.toFloat();
  unsigned long now = millis();

  if (prev_time > 0 && (lat_float != prev_lat || lon_float != prev_lon)) {
    float distance = calculateDistance(prev_lat, prev_lon, lat_float, lon_float);
    float deltaTime = (now - prev_time) / 1000.0;
    float manual_speed = distance / deltaTime;

    if (manual_speed > 0.1 && manual_speed < 100) {
      gps.speed = manual_speed;
      last_valid_speed = manual_speed;
    } else if (gps_speed_mps > 0.1 && gps_speed_mps < 100) {
      gps.speed = gps_speed_mps;
      last_valid_speed = gps.speed;
    } else {
      gps.speed = last_valid_speed;
    }
  } else {
    gps.speed = last_valid_speed;
  }

  String date_raw = splitString(_data, ',', 4);
  String time_raw = splitString(_data, ',', 5);

  if (date_raw.length() == 6 && time_raw.length() >= 6) {
    int day = date_raw.substring(0, 2).toInt();
    int month = date_raw.substring(2, 4).toInt();
    int year = 2000 + date_raw.substring(4, 6).toInt();

    int hour = time_raw.substring(0, 2).toInt();
    int minute = time_raw.substring(2, 4).toInt();
    int second = time_raw.substring(4, 6).toInt();

  hour += 7;
  if (hour >= 24) {
    hour -= 24;
    day += 1;

    int daysInMonth;
    switch (month) {
      case 1: case 3: case 5: case 7: case 8: case 10: case 12:
        daysInMonth = 31; break;
      case 4: case 6: case 9: case 11:
        daysInMonth = 30; break;
      case 2:
        daysInMonth = (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) ? 29 : 28;
        break;
      default:
        daysInMonth = 30;
    }

    if (day > daysInMonth) {
      day = 1;
      month += 1;
      if (month > 12) {
        month = 1;
        year += 1;
      }
    }
  }

  char timeFormatted[9];
  char dayStr[3], monthStr[3];
  sprintf(timeFormatted, "%02d:%02d:%02d", hour, minute, second);
  sprintf(dayStr, "%02d", day);
  sprintf(monthStr, "%02d", month);

  gps.timestamp = String(dayStr) + "-" + String(monthStr) + "-" + String(year) + " " + String(timeFormatted);
} else {
  gps.timestamp = "00-00-0000 00:00:00";
}

  prev_lat = lat_float;
  prev_lon = lon_float;
  prev_time = now;

  return gps;
}

void resetMQTTConnection() {
  Serial.println("[MQTT] Reset MQTT Connection");
  SerialAT.println("AT+CMQTTDISC=0,120");
  delay(100);
  while (SerialAT.available()) SerialAT.read();

  SerialAT.println("AT+CMQTTREL=0");
  delay(100);
  while (SerialAT.available()) SerialAT.read();

  SerialAT.println("AT+CMQTTSTOP");
  delay(100);
  while (SerialAT.available()) SerialAT.read();

  delay(500);
}


void MQTTStart()
{
  unsigned long seed = millis();
  const char charSet[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";

  Serial.println("Starting Randomize Topic.");
  String client_id;
  for (int i = 0; i < 10; i++) {
    int randomIndex = (seed >> i) % (sizeof(charSet) - 2);
    client_id += charSet[randomIndex];
  }

  resetMQTTConnection();

  while (SerialAT.available()) SerialAT.read(); 
  String start = sendAT("AT+CMQTTSTART", "+CMQTTSTART: 0");
  delay(500);

  if (start.indexOf("+CMQTTSTART: 23") != -1 || start.indexOf("+CMQTTSTART: 0") != -1)
  {
    Serial.println("MQTT Opened");

    while (SerialAT.available()) SerialAT.read();
    String client_acquired = sendAT("AT+CMQTTACCQ=0,\"" + client_id + "\",0,4");
    delay(500);
    Serial.println("Client id: " + client_id);

    while (SerialAT.available()) SerialAT.read();
    String connection = sendAT("AT+CMQTTCONNECT=0,\"tcp://" + broker_ip + "\",60,1");
    if (connection.indexOf("+CMQTTCONNECT: 0,13") != -1) {
      Serial.println("[MQTT] Connection failed, retrying...");
      sendAT("AT+CMQTTDISC=0, 120");
      sendAT("AT+CMQTTREL=0");
      sendAT("AT+CMQTTSTOP");
    }
    return;
  }

  Serial.println("[MQTT] CMQTTSTART gagal");
  return;
}


bool publish(const String &payload) {
  String topic = getData("/topic.txt");
  if (topic.length() == 0) {
    Serial.println("[MQTT] Topik kosong, membuat ulang...");
    randomizeMQTTTopic();
    topic = getData("/topic.txt");
    if (topic.length() == 0) {
      Serial.println("[MQTT] Gagal mendapatkan topik. Abort publish.");
      return false;
    }
  }

  HardwareSerial &modem = SerialAT;

  auto waitForOK = [&](unsigned long timeout = 3000) -> bool {
    unsigned long start = millis();
    String response;
    while (millis() - start < timeout) {
      if (modem.available()) {
        char c = modem.read();
        response += c;
        if (response.indexOf("OK") >= 0) return true;
        if (response.indexOf("ERROR") >= 0) return false;
      }
    }
    Serial.println("[MQTT] Timeout tunggu OK");
    return false;
  };

  auto sendWithPrompt = [&](const String &cmd, char prompt = '>') -> bool {
    modem.println(cmd);
    unsigned long start = millis();
    while (millis() - start < 3000) {
      if (modem.available()) {
        char c = modem.read();
        if (c == prompt) return true;
      }
    }
    Serial.printf("[MQTT] Timeout prompt %c: %s\n", prompt, cmd.c_str());
    return false;
  };

  while (modem.available()) modem.read();

  if (!sendWithPrompt("AT+CMQTTTOPIC=0," + String(topic.length()))) {
    goto reconnect;
  }

  modem.print(topic);
  if (!waitForOK()) {
    goto reconnect;
  }

  Serial.println("[MQTT] Kirim CMQTTPAYLOAD");
  if (!sendWithPrompt("AT+CMQTTPAYLOAD=0," + String(payload.length()))) {
    goto reconnect;
  }

  modem.print(payload);
  if (!waitForOK()) {
    goto reconnect;
  }

  Serial.println("[MQTT] Kirim CMQTTPUB");
  modem.println("AT+CMQTTPUB=0,0,120,1");
  if (!waitForOK()) {
    goto reconnect;
  }
  Serial.println("[MQTT] Publish sukses");
  return true;

reconnect:
  Serial.println("[MQTT] Publish gagal total, melakukan reconnect MQTT");
  modem.println("AT+CMQTTDISC=0,120");
  waitForOK();
  modem.println("AT+CMQTTREL=0");
  waitForOK();
  modem.println("AT+CMQTTSTOP");
  waitForOK();
  delay(500);
  MQTTStart();
  return false;
}

SIM7600 getDeviceInfo()
{
  SIM7600 device;

  String signal_data = sendAT("AT+CSQ");
  String raw_signal_data = splitString(signal_data, ':');
  raw_signal_data.replace(" ", "");
  String rssi = splitString(raw_signal_data, ',');
  String ber = splitString(raw_signal_data, ',', 1);

  device.signalStrength = rssi.toInt();
  device.errorRate = ber.toInt();

  return device;
}