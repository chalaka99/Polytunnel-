#include<LiquidCrystal_I2C.h>
LiquidCrystal_I2C lcd(0x27,16,4);

#include <ESP32Time.h>
ESP32Time rtc(0);                    // offset in seconds GMT+1

#include <Adafruit_Sensor.h>
#include "DHT.h"

#include <WiFi.h>
#include "secrets.h"
#include "ThingSpeak.h"     // always include thingspeak header file after other header files and custom macros

#define sm_power 23         // Soil_moisture sensor power
#define sm_1d 33            // Soil_moisture sensor_1 data pin
//#define sm_2d 34          // Soil_moisture sensor_2 pin
//#define sm_3d 35          // Soil_moisture sensor_3 pin

#define sm_1_pot 32               // select the input pin for the potentiometer of soil moisture sensor 
#define dht_temp_1_pot 35         // select the input pin for the potentiometer of dht temperature 

#define wp_1 25                  // water pump 1
//#define pump_2 13              // water pump 2
#define mf_1_out 13         // mist fan pin

#define battery_s_input 26              // battery state 

#define wifi_state_led 27     // wifi state led 1 for no internet 

char ssid[] = "accimt_auditorium2";     // your network SSID (name) 
char pass[] = "Aud@acc123";   // your network password
int keyIndex = 0;           // your network key Index number (needed only for WEP)
WiFiClient  client;

unsigned long myChannelNumber = 2197413;
const char * myWriteAPIKey = "RHGQUZKZO4MIOPJC";
const char * myCounterReadAPIKey = "KSRYA7DTFZS78CK3";

#include "time.h"                              // setting time by retriving from ntp server 

const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 19800;
const int   daylightOffset_sec = 0;

void printLocalTime();

int c = 0;                     // counter declaration for uploading to things speak
int a = 0;                     // counter for waiting to conect to wifi before sending sms

DHT dht1(19, DHT22);            // Sensor_1 output pin and sensor type
//DHT dht2(20, DHT22);            // Sensor_1 output pin and sensor type

float h,h1, h2;                      // humidity
float t,t1, t2;                      // temperature
int s;                        // soil
char error;

int sm_1_setval = 0;            // variable to store the value coming from the soil moisture set value by user through potentiometer
int dht_temp_1_setval = 0;       // variable to store the value coming from the dht set value potentimeter by user

void dht22_read_fails_Checker1();
//void dht22_read_fails_Checker2();
int connecting_to_wifi();
void write_to_thingspeak();
void write_to_thingspeak_dht_error();
void write_to_thingspeak_dht_ok();
void lcd_display();
int soil_moisture();

int get_hours();

int sm_pot_m_1();       //soil moisture sensor potentiometer mapping 1
void watering_wp_1();   //water pump turn on and off

int dht_temp_pot_m_1(); //dht temp sensor potentiometer mapping 1
void Mistfan_1();    //cooling fan turn on and off

void battery_state();    //Battery state 

void setup() {
  Serial.begin(115200);  //Initialize serial
  
  lcd.init();
  lcd.backlight();
                                                              //  rtc.setTime(0, 0, 0, 23, 6, 2023);  // 23rd Jun 2023 00:00:00
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  
  WiFi.mode(WIFI_STA);   
  ThingSpeak.begin(client);  // Initialize ThingSpeak

  dht1.begin();

  pinMode(sm_power, OUTPUT);       // Soil sensor power pin define
  digitalWrite(sm_power, LOW);     // Initially keep the soil sensor OFF

  pinMode(battery_s_input,INPUT);
  
  pinMode(wp_1,OUTPUT);
  pinMode(wifi_state_led,OUTPUT);
  pinMode(dht_temp_1_pot,INPUT);
  pinMode(mf_1_out,OUTPUT);

}

void loop() {

  delay(10000);                     //10s delay

  h1 = dht1.readHumidity();       // Read humidity
  t1 = dht1.readTemperature();    // Read temperature as Celsius (the default)
/*
  h2 = dht2.readHumidity();       // Read humidity
  t2 = dht2.readTemperature();    // Read temperature as Celsius (the default)
*/

  dht22_read_fails_Checker1(t1,h1);
  //dht22_read_fails_Checker2(t2,h2);

  dht_temp_1_setval= analogRead(dht_temp_1_pot); // read dht temp 1 potentiometer reading and save as set value 1
  Serial.print("dht_temp_1_pot : ");
  Serial.println(dht_temp_1_setval);
  
  int dht_temp_1_map_setval_1 = dht_temp_pot_m_1(dht_temp_1_setval);// set value 1 mapped and saved
  Mistfan_1(t,dht_temp_1_map_setval_1);//passed sensor 1 value and mapped set value to turn on fan using cf_1_out

  int s = read_soil_sensor();         // read from soil sensor 1 and save to variable s
  s=soil_moisture(s);                 // map soil sensor 1 value using soil moisture and save to s

  sm_1_setval = analogRead(sm_1_pot); // read soil senor 1 potentiometer reading and save as set value 1
  Serial.print("sm_1_pot : ");
  Serial.println(sm_1_setval);
  
  int sm_1_map_setval_1 = sm_pot_m_1(sm_1_setval); // set value 1 mapped and saved
  watering_wp_1(s,sm_1_map_setval_1);  //passed sensor 1 value and mapped set value to wattering using wp1

  a = connecting_to_wifi(a);
      
  printLocalTime();
  
  int hrs = rtc.getHour(true);              // int hrs = rtc.getMinute();    ......use this for testing    
  
  if (hrs == 10 && c == 0){                              // if (hrs == 1){ ..... use this for testing
    write_to_thingspeak(t,h,s);
   // rtc.setTime(0, 0, 10, 23, 6, 2023);  // 23rd Jun 2023 10:00:00
    c=1;                                  //counter
  }
  
  if (hrs == 16 && c == 1){
    write_to_thingspeak(t,h,s);
   // rtc.setTime(0, 0, 16, 23, 6, 2023);  // 23rd Jun 2023 16:00:00
    c=0;                                  // counter
  }

  lcd_display(t1,h1,s);

  battery_state();

}

int connecting_to_wifi(int a)
{
  // Connect or reconnect to WiFi
  if(WiFi.status() != WL_CONNECTED){

    Serial.print("counter for not connect: ");
    Serial.println(a);
    digitalWrite(wifi_state_led,HIGH);                // indication NOT connect to internet
    
    Serial.print("Attempting to connect to SSID: ");
    Serial.println(SECRET_SSID);
    WiFi.begin(ssid, pass);

    if (a==10){                                     // a for counting NOT connect to internet
      Serial.println("please connect device to internet");
    }
    a++;
  }
  
  else
  {
    Serial.println("\nConnected to internet.");
    a=0;
    digitalWrite(wifi_state_led,LOW);                // indication connect to internet
  }
  return a;
}

 void write_to_thingspeak(float t,float h, int s)
 {
  // set the fields with the values
  ThingSpeak.setField(1, t);
  ThingSpeak.setField(2, h);
  ThingSpeak.setField(3, s);

  // write to the ThingSpeak channel
  int x = ThingSpeak.writeFields(myChannelNumber, myWriteAPIKey);
  if(x == 200){
    Serial.println("Channel update successful.");
    digitalWrite(wifi_state_led,LOW);                 // indication connect to internet
  }
  else{
    Serial.println("Problem updating channel. HTTP error code " + String(x));
    digitalWrite(wifi_state_led,HIGH);                // indication NOT connect to internet
  }
}

void dht22_read_fails_Checker1(float t, float h)
 {
    // Check if any reads failed and exit early (to try again).
  if (isnan(h) || isnan(t)) {
    Serial.println(F("Failed to read from DHT sensor!"));
    write_to_thingspeak_dht_error();
  }
  else{
    write_to_thingspeak_dht_ok();
  }
}
/*
void dht22_read_fails_Checker2(float t, float h)
 {
    // Check if any reads failed and exit early (to try again).
  if (isnan(h) || isnan(t)) {
    Serial.println(F("Failed to read from DHT sensor!"));

    h2 = dht1.readHumidity();       // Read humidity
    t2 = dht1.readTemperature();    // Read temperature as Celsius (the default)

    return;
  }
}
*/
int read_soil_sensor() {
  digitalWrite(sm_power, HIGH);  // Turn the sensor ON
  delay(20);                                // Allow power to settle
  int val = analogRead(sm_1d);   // Read the analog value from sensor
  digitalWrite(sm_power, LOW);   // Turn the sensor OFF
  return val;                    // Return analog moisture value
}

void lcd_display(int t,int h,int s)
{
  lcd.setCursor(0,0);
  lcd.print("Temp: ");
  lcd.setCursor(6,0);
  lcd.print(t);
  lcd.setCursor(14,0);
  lcd.print("c");

  lcd.setCursor(0,1);
  lcd.print("Humidity: ");
  lcd.setCursor(10,1);
  lcd.print(h);
  
  lcd.setCursor(-4,2);
  lcd.print("Soil Mois: ");
  lcd.setCursor(7,2);
  lcd.print(s);
  lcd.setCursor(15,2);

  Serial.print("Temperature: ");
  Serial.println(t);
  Serial.print("Humidity: ");
  Serial.print(h);
  Serial.println(" %");
  Serial.print("Soil : ");
  Serial.print(s);
  Serial.println(" %");  
 // Serial.println(rtc.getTime("%A, %B %d %Y %H:%M:%S"));    // 23rd Jun 2023 10:00:00 printing time
}

int soil_moisture(int s)
{
  int x =map(s,4095,0,0,100);
  return x;
}

int sm_pot_m_1(int potsenVal_1)
{
  int y = map(potsenVal_1,0,4095,10,80);
  Serial.print("sm_pot_1 value : ");
  Serial.println(y);

  //lcd.clear();
  lcd.setCursor(-4,3);
  lcd.print("SM_s: ");
  lcd.setCursor(2,3);
  lcd.print(y);
  
  return y;
}

void watering_wp_1(int s,int sm_1_map_setval_1)
{
  if (s<=sm_1_map_setval_1)
  {
    digitalWrite(wp_1,HIGH);
    Serial.println("WP_Motor ON");
  }
  else{
    digitalWrite(wp_1,LOW);
    Serial.println("WP_Motor OFF");
  }
}

void printLocalTime(){
  struct tm timeinfo;
  if(!getLocalTime(&timeinfo)){
    Serial.println("Failed to obtain time");
    return;
  }
  Serial.println(&timeinfo, "%A, %B %d %Y %H:%M:%S");
}

void battery_state()
{
  bool battery_s = digitalRead(battery_s_input);
  if (battery_s==1){
    Serial.println("Please charge the battery");
      lcd.setCursor(-4,3);
      lcd.print("Plug to charger: ");
  }
  else{
    Serial.println("Battery charge available");
     // lcd.setCursor(-4,3);
     // lcd.print("Charge Available: ");
  }
}

int dht_temp_pot_m_1(int potTempsenVal_1)
{
  int y = map(potTempsenVal_1,0,4095,20,40);
  Serial.print("Mapped value Temp: ");
  Serial.println(y);

  lcd.setCursor(5,3);
  lcd.print("T_s: ");
  lcd.setCursor(10,3);
  lcd.print(y);
  
  return y;
}

void Mistfan_1(int t,int dht_temp_1_map_setval_1)
{
  if (t>=dht_temp_1_map_setval_1)
  {
    digitalWrite(mf_1_out,HIGH);
    Serial.println("CF_Motor ON");
  }
  else{
    digitalWrite(mf_1_out,LOW);
    Serial.println("CF_Motor OFF");
  }
}

void write_to_thingspeak_dht_error()
{
  ThingSpeak.setField(4,"DHT error");

    // write to the ThingSpeak channel
  int x = ThingSpeak.writeFields(myChannelNumber, myWriteAPIKey);
  if(x == 200){
    Serial.println("Channel update successful.");
    digitalWrite(wifi_state_led,LOW);                 // indication connect to internet
  }
  else{
    Serial.println("Problem updating channel. HTTP error code " + String(x));
    digitalWrite(wifi_state_led,HIGH);                // indication NOT connect to internet
  }
}
void write_to_thingspeak_dht_ok()
{
  ThingSpeak.setField(4,"DHT OK");

    // write to the ThingSpeak channel
  int x = ThingSpeak.writeFields(myChannelNumber, myWriteAPIKey);
  if(x == 200){
    Serial.println("Channel update successful.");
    digitalWrite(wifi_state_led,LOW);                 // indication connect to internet
  }
  else{
    Serial.println("Problem updating channel. HTTP error code " + String(x));
    digitalWrite(wifi_state_led,HIGH);                // indication NOT connect to internet
  }
}
/*
void read_from_request()
{
  
}
*/