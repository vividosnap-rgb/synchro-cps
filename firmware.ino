#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP085.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define BUZZER_SIG 12  

Adafruit_MPU6050 mpu;
Adafruit_BMP085 bmp;
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

float baseline_accel = 9.81;
float baseline_temp = 25.0;

const float VIB_DELTA_THRESH = 0.30;   
const float TEMP_DELTA_THRESH = 0.4;  

void setup() {
  Serial.begin(115200);

  pinMode(BUZZER_SIG, OUTPUT);
  digitalWrite(BUZZER_SIG, LOW); 

  Wire.begin(21, 22); 
  Wire.setClock(100000); 
  delay(100);

  if (display.begin(SSD1306_SWITCHCAPVCC, 0x3C) || display.begin(SSD1306_SWITCHCAPVCC, 0x3D)) {
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setTextSize(1);
    display.setCursor(0, 10);
    display.println(F("SYNCHRO-CPS Init..."));
    display.println(F("Calibrating Edge..."));
    display.display();
  }

  if (!mpu.begin(0x68)) {
    mpu.begin(0x69);
  }
  mpu.setAccelerometerRange(MPU6050_RANGE_2_G);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);

  bmp.begin();
  
  // Baseline Calibrations
  float total_temp = 0;
  for (int i = 0; i < 10; i++) {
    total_temp += bmp.readTemperature();
    delay(30);
  }
  baseline_temp = total_temp / 10.0;

  float total_mag = 0;
  for (int i = 0; i < 10; i++) {
    sensors_event_t a, g, t;
    mpu.getEvent(&a, &g, &t);
    float mag = sqrt(a.acceleration.x * a.acceleration.x +
                     a.acceleration.y * a.acceleration.y +
                     a.acceleration.z * a.acceleration.z);
    total_mag += mag;
    delay(20);
  }
  baseline_accel = total_mag / 10.0;
  if (baseline_accel < 1.0) baseline_accel = 9.81; 

  delay(200);
}

void loop() {
  sensors_event_t a, g, t;
  mpu.getEvent(&a, &g, &t);
  float current_mag = sqrt(a.acceleration.x * a.acceleration.x +
                           a.acceleration.y * a.acceleration.y +
                           a.acceleration.z * a.acceleration.z);
  float live_vib = abs(current_mag - baseline_accel);

  float current_temp = bmp.readTemperature();
  float temp_diff = abs(current_temp - baseline_temp);

  String status_msg = "";
  String action_msg = "";
  int state_code = 0; // 0=NORMAL, 1=CRITICAL FAULT, 2=THERMAL DRIFT, 3=OVERLOAD
  bool trigger_alarm = false;

  if (live_vib > VIB_DELTA_THRESH && temp_diff < TEMP_DELTA_THRESH) {
    status_msg = "CRITICAL FAULT";
    action_msg = "True Fault Det.";
    state_code = 1;
    trigger_alarm = true; 
  } 
  else if (temp_diff >= TEMP_DELTA_THRESH && live_vib <= VIB_DELTA_THRESH) {
    status_msg = "THERMAL DRIFT";
    action_msg = "False Alarm Off";
    state_code = 2;
    trigger_alarm = false; 
  } 
  else if (live_vib > VIB_DELTA_THRESH && temp_diff >= TEMP_DELTA_THRESH) {
    status_msg = "SYSTEM OVERLOAD";
    action_msg = "Multi-Fault Det.";
    state_code = 3;
    trigger_alarm = true; 
  } 
  else {
    status_msg = "SYSTEM NORMAL";
    action_msg = "Monitoring Edge";
    state_code = 0;
    trigger_alarm = false; 
  }

  // Actuate Buzzer Output
  if (trigger_alarm) {
    digitalWrite(BUZZER_SIG, HIGH);
  } else {
    digitalWrite(BUZZER_SIG, LOW);
  }

  // Output Structured CSV Line over Serial
  // Format: Milliseconds, Vibration_Delta, Temp_Diff, State_Code
  Serial.print(millis());
  Serial.print(",");
  Serial.print(live_vib, 2);
  Serial.print(",");
  Serial.print(temp_diff, 2);
  Serial.print(",");
  Serial.println(state_code);

  // OLED Display Render
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("=== SYNCHRO-CPS ==="));
  display.setCursor(0, 16);
  display.print(F("Vib:")); display.print(live_vib, 1);
  display.print(F(" T:")); display.print(current_temp, 1); display.println(F("C"));
  display.setCursor(0, 34);
  display.print(F("State: "));
  display.println(status_msg);
  display.setCursor(0, 48);
  display.print(F("Mode : "));
  display.println(action_msg);
  display.display();

  delay(100);
}
