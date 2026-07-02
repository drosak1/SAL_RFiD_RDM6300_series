//External 16MHz

#include <avr/wdt.h> //włączamy bibliotekę watchdoga do programu
#include <Wire.h>
#include <EEPROM.h>

#define CARD_LEN      13
#define RECORD_SIZE   14
#define MAX_CARDS     (EEPROM.length() / RECORD_SIZE)

/*
i2c -> CLOCK A5
i2c -> DATA A4

SERIAL_5N1
SERIAL_6N1
SERIAL_7N1
SERIAL_8N1 (the default)
SERIAL_5N2
SERIAL_6N2
SERIAL_7N2
SERIAL_8N2
SERIAL_5E1: even parity
SERIAL_6E1
SERIAL_7E1
SERIAL_8E1
SERIAL_5E2
SERIAL_6E2
SERIAL_7E2
SERIAL_8E2
SERIAL_5O1: odd parity
SERIAL_6O1
SERIAL_7O1
SERIAL_8O1
SERIAL_5O2
SERIAL_6O2
SERIAL_7O2
SERIAL_8O2

WDTO_15MS    // 15 ms  
WDTO_30MS    // 30 ms  
WDTO_60MS    // 60 ms  
WDTO_120MS   // 120 ms  
WDTO_250MS   // 250 ms  
WDTO_500MS   // 500 ms  
WDTO_1S      // 1 s  
WDTO_2S      // 2 s  
WDTO_4S      // 4 s  
WDTO_8S      // 8 s
*/

//TRIPUS RAMKA -> <02>-0 014940000000000<0D><0A>  waga RADWAG P2000B5 -> 7bit 1200 bit/s N 1 stoop bit

String rs232buff="";
String i2cbuff="";

bool i2c_ready = false;

uint8_t count_to_send_RFiD = 0;
bool send_RFiD = false;
bool rfid_start = false;

bool buff_ready = false;
bool message_was_send = false;

uint16_t LED_BUILTIN_step=0;

uint16_t RS232_counter = 0;

uint8_t dobij_zlecenie = 0;

int counter_option = 7;  //if HIGH CounterA & CounterB if LOW only CounterA
int TRIGGER_B      = 9;

unsigned long int counter = 0;

const byte INPUT_PIN_D2   = 2;  // jeśli jest zworka to nie wysyła '\n' na koncu ramki
const byte INPUT_PIN_D3   = 3;  // jesli jest zworka to nie wysyła 

const byte OUTPUT_BUZZER  = 4;

const byte INPUT_PIN_add_card   = 5;
const byte INPUT_PIN_remove_card   = 6;
const byte OUTPUT_KEY = 7;

const byte INPUT_PIN_listCards = 8;

//Szukanie karty
bool cardExists(const String &card)
{
    if (card.length() != CARD_LEN)
        return false;

    char buf[CARD_LEN + 1];
    for (int i = 0; i < MAX_CARDS; i++)
    {
        int addr = i * RECORD_SIZE;
        if (EEPROM.read(addr) != 0x01)
            continue;
        for (int j = 0; j < CARD_LEN; j++)
            buf[j] = EEPROM.read(addr + 1 + j);
        buf[CARD_LEN] = '\0';
        if (card.equals(buf))
            return true;
    }
    return false;
}

//Dodawanie karty
bool addCard(const char *card)
{
    //Serial.print(strlen(card));
    if (strlen(card) != CARD_LEN)
        return false;

    for (int i = 0; i < MAX_CARDS; i++)
    {
        int addr = i * RECORD_SIZE;

        if (EEPROM.read(addr) == 0xFF)
        {
            //Serial.println("$");
            EEPROM.write(addr, 0x01);
            for (int j = 0; j < CARD_LEN; j++)
                EEPROM.write(addr + 1 + j, card[j]);
            return true;
        }
    }

    return false;
}

//Usuwanie karty
bool removeCard(const String &card)
{
    char buf[CARD_LEN + 1];
    for (int i = 0; i < MAX_CARDS; i++)
    {
        int addr = i * RECORD_SIZE;
        if (EEPROM.read(addr) != 0x01)
            continue;
        for (int j = 0; j < CARD_LEN; j++)
            buf[j] = EEPROM.read(addr + 1 + j);
        buf[CARD_LEN] = '\0';
        if (card.equals(buf))
        {
            EEPROM.write(addr, 0xFF);
            return true;
        }
    }
    return false;
}

//Wyświetlenie wszystkich kart
void listCards()
{
    char buf[CARD_LEN + 1];
    Serial.println("cards -> ");
    for (int i = 0; i < MAX_CARDS; i++)
    {
        int addr = i * RECORD_SIZE;
        if (EEPROM.read(addr) != 0x01)
            continue;
        for (int j = 0; j < CARD_LEN; j++)
            buf[j] = EEPROM.read(addr + 1 + j);
        buf[CARD_LEN] = '\0';
        Serial.println(buf);
    }
}



void setup() {
  //cli(); //stop interrupts for till we make the settings
  wdt_enable(WDTO_8S); //aktywujemy watchdog z argumentem czasu - w tej sytuacji 1 sekunda
  Serial.begin(9600); //master serial Pin0 RX, Pin1 Tx

  Wire.begin(9);
  Wire.onRequest(requestEvent);

  pinMode(INPUT_PIN_D2, INPUT_PULLUP);
  pinMode(INPUT_PIN_D3, INPUT_PULLUP);
  pinMode(INPUT_PIN_add_card, INPUT_PULLUP);
  pinMode(INPUT_PIN_remove_card, INPUT_PULLUP);
  pinMode(INPUT_PIN_listCards, INPUT_PULLUP);

  pinMode(OUTPUT_BUZZER, OUTPUT);
  pinMode(OUTPUT_KEY, OUTPUT);
  digitalWrite(OUTPUT_BUZZER,HIGH);
  delay(500);
  digitalWrite(OUTPUT_BUZZER,LOW);

  //for (int i = 0; i < 1024; i++) EEPROM.write(i,0xFF);
  //for (int i = 0; i < 1024; i++) Serial.write(EEPROM.read(i));
}

void loop() {
  // put your main code here, to run repeatedly:
  wdt_reset(); //reset zegara watchdog 

  LED_BUILTIN_step++;
  //int LED_BUILTIN = 13;
  if (LED_BUILTIN_step<20000) { digitalWrite(LED_BUILTIN,0);}
  if (LED_BUILTIN_step>20000) { digitalWrite(LED_BUILTIN,1);}
  if (LED_BUILTIN_step>40000) { LED_BUILTIN_step=0; wdt_reset();}

  if(digitalRead(INPUT_PIN_listCards) == LOW) { listCards(); delay(1500);}
  
  if (RS232_counter>0) RS232_counter++;
  //zerowanie buffora po czasie
  if (RS232_counter > 60000) {
    RS232_counter = 0;
    message_was_send = false;
    //rs232buff = "";
    delay(1000);
    if(digitalRead(INPUT_PIN_D3)==HIGH){
      Serial.println("RFI0EMPTY");
    }
    i2cbuff = "";
  }
}


void serialEvent() {
  while (Serial.available()) {
      RS232_counter = 1; //przychodzace dane
      char c = (char)Serial.read();
      //Serial.println(int(c));
      if(int(c)==3) {
        //Serial.println(count_to_send_RFiD);
        if(count_to_send_RFiD>2) rfid_start = true;
        if((count_to_send_RFiD>3) and (rfid_start == true)) buff_ready = true;
        if(message_was_send == false) count_to_send_RFiD ++;
      }
      if((buff_ready == false) and (rfid_start==true) and (int(c)!=2)) if (isAlphaNumeric(c)==true) rs232buff = rs232buff + c;
      //if(rs232buff.length()>60) { rs232buff=""; rfid_start=false; buff_ready == false; RS232_counter = 0; count_to_send_RFiD=0;}
      if(message_was_send == false) {
        if(buff_ready){
          rfid_start = false;
          count_to_send_RFiD=0;
          digitalWrite(OUTPUT_BUZZER,HIGH);
          i2cbuff = rs232buff;
          Serial.print("RFI0");
          if(digitalRead(INPUT_PIN_D2)==HIGH){
            Serial.println(rs232buff);
          }
          else{
            Serial.print(rs232buff);
          }
          if(digitalRead(INPUT_PIN_add_card)==LOW){
            addCard(rs232buff.c_str());
            Serial.print(" *addCard* ");
          }
          if(digitalRead(INPUT_PIN_remove_card)==LOW){
            removeCard(rs232buff);
            Serial.print(" *removeCard* ");
          }
          if (cardExists(rs232buff))
          {
              Serial.print(" *ok* ");
              digitalWrite(OUTPUT_KEY,HIGH);
              delay(3000);
              digitalWrite(OUTPUT_KEY,LOW);
          }
          buff_ready = false;
          rs232buff = "";
          message_was_send = true;
          
          delay(500);
          digitalWrite(OUTPUT_BUZZER,LOW);
        }
      }
  }
}

//i2c event <-> system
void requestEvent() {
  if(i2cbuff.length()>2){
    Wire.write(i2cbuff.c_str());
    i2cbuff = "";
  }
  else{
    Wire.write("*");
  }
}