#include <avr/sleep.h>
#include <Wire.h>
#include <EnableInterrupt.h>
#include <TimerOne.h>
#include <LiquidCrystal_I2C.h>

#define NUM_LEDS 4
#define RED_PIN 6
#define POT_PIN A0

enum State {
  INIT,
  SLEEPING,
  START,
  PLAY,
  GAME_OVER
};

bool readButtonState(int);
int readDifficulty();
void ISRButton(int);
void fadingLS();
void setGameRounds();
void playGameRound();
void setGreenLeds(int);
void setSleepMode();
void setInitialState();
void increaseScore();
void showScore();
void ISRButtonPin2();
void ISRButtonPin3();
void ISRButtonPin4();
void ISRButtonPin5();
void setButtonFlagsState(bool);

LiquidCrystal_I2C lcd(0x27, 16, 2);
const int buttonPins[NUM_LEDS] = {2, 3, 4, 5};
const int ledPins[NUM_LEDS] = {8, 9, 10, 11};
const long debounceDelay = 200;
const unsigned int T1min = 1000;

unsigned int currentSequence[NUM_LEDS] = {1, 2, 3, 4};
unsigned long lastDebounceTimes[NUM_LEDS] = {0, 0, 0, 0};
volatile bool buttonPressed[NUM_LEDS] = {false, false, false, false};
int currentButtonStates[NUM_LEDS] = {LOW, LOW, LOW, LOW};
int previousButtonStates[NUM_LEDS] = {HIGH, HIGH, HIGH, HIGH};

unsigned long initMs = 0;
unsigned int score = 0;
unsigned int T1 = 10000;

volatile State currentState = INIT;
unsigned int factor = 10;
volatile int fadeAmount = 5;
volatile int brightness = 0;

void setup() {
  randomSeed(analogRead(A1));
  for(int i = 0; i < NUM_LEDS; i++) {
    pinMode(buttonPins[i], INPUT_PULLUP);
    pinMode(ledPins[i], OUTPUT);
  }
  pinMode(RED_PIN, OUTPUT);
  pinMode(POT_PIN, INPUT);
  Serial.begin(9600);
  setGreenLeds(LOW);
  lcd.init();
  lcd.backlight();
  lcd.clear();
  enableInterrupt(buttonPins[0], ISRButtonPin2, RISING);
  Timer1.initialize(10000);
  Timer1.attachInterrupt(fadingLS);
  Timer1.start();
}

void loop() {
  State backupState;
  noInterrupts();
  backupState = currentState;
  interrupts();
  switch(backupState) {
    case INIT:
      setInitialState();
      break;
    case SLEEPING:
      setSleepMode();
      break;
    case START:
      setGameRounds();
      break;
    case PLAY:
      playGameRound();
      break;
    case GAME_OVER:
      showScore();
      break;
  };
}

void fadingLS() {
  analogWrite(RED_PIN, brightness);
  brightness = brightness + fadeAmount;
  if(brightness <= 0 || brightness >= 255) {
    fadeAmount = -fadeAmount;
  }
}

int readDifficulty() {
  int potState = analogRead(POT_PIN);
  return map(potState, 0, 1023, 1, 4);
}

void setGreenLeds(int State) {
  for(int i = 0; i < NUM_LEDS; i++) {
    digitalWrite(ledPins[i], State);
  }
}

void setSleepMode() {
  digitalWrite(RED_PIN, LOW);
  setGreenLeds(LOW);
  lcd.noBacklight();
  set_sleep_mode(SLEEP_MODE_PWR_DOWN);
  sleep_enable();
  sleep_mode();
  sleep_disable();
  initMs = millis();
  currentState = INIT;
  delay(200);
  noInterrupts();
  buttonPressed[0] = false;
  interrupts();
  lcd.backlight();
}

void setInitialState() {
  static bool lcdShow = false;
  if(!lcdShow) {
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("Welcome to TOS!");
    lcd.setCursor(0, 1);
    lcd.print("Press B1 to Start");
    lcdShow = true;
  }
  if(initMs == 0) {
    initMs = millis();
  }
  if (readButtonState(0)) {
    lcdShow = false;
    currentState = (currentState == INIT) ? START : INIT;
    initMs = 0;
    return;
  }
  if(millis() - initMs > 10000) {
    lcdShow = false;
    currentState = SLEEPING;
  }
}

void shuffleSequence() {
  for (int i = NUM_LEDS - 1; i > 0; i--) {
    int j = random(0, i + 1);
    int temp = currentSequence[i];
    currentSequence[i] = currentSequence[j];
    currentSequence[j] = temp;
  }
  lcd.clear();
  lcd.setCursor(0, 0);
  for(int i = 0; i < NUM_LEDS; i++) {
    lcd.print(currentSequence[i]);
  }
}

void setGameRounds() {
  Timer1.stop();
  disableInterrupt(buttonPins[0]);
  digitalWrite(RED_PIN, LOW);
  int difficulty = readDifficulty();
  factor = 500 * difficulty;
  score = 0;
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("GO");
  delay(2000);
  currentState = PLAY;
  enableInterrupt(buttonPins[0], ISRButtonPin2, RISING);
  enableInterrupt(buttonPins[1], ISRButtonPin3, RISING);
  enableInterrupt(buttonPins[2], ISRButtonPin4, RISING);
  enableInterrupt(buttonPins[3], ISRButtonPin5, RISING);
}

void clearButtons() {
  for (int i = 0; i < NUM_LEDS; i++) {
    buttonPressed[i] = false;
    lastDebounceTimes[i] = 0;
  }
}

void playGameRound()
{
  clearButtons();
  shuffleSequence();
  unsigned long start = millis();
  int sequenceIndex = 0;
  while (sequenceIndex < 4 && currentState == PLAY) {
    if(millis() - start > T1) {
      currentState = GAME_OVER;
    }
    for (unsigned int i = 0; i < NUM_LEDS; i++) {
      if(readButtonState(i)) {
        digitalWrite(ledPins[i], HIGH);
        delay(200);
        digitalWrite(ledPins[i], LOW);
        if ((i + 1) == currentSequence[sequenceIndex]) {
          sequenceIndex++;
        } else {
          currentState = GAME_OVER;
        }
      }
    }
  }
  if (sequenceIndex == 4) {
    increaseScore();
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("GOOD! Score: ");
    lcd.setCursor(0, 1);
    lcd.print(score);
    T1 -= factor;
    if(T1 < T1min)
    {
      T1 = T1min;
    }
    setGreenLeds(LOW);
  }
  delay(1000);
}

void ISRButton(int pinNumber) {
  buttonPressed[pinNumber] = true;
}

void ISRButtonPin2() {ISRButton(0);}
void ISRButtonPin3() {ISRButton(1);}
void ISRButtonPin4() {ISRButton(2);}
void ISRButtonPin5() {ISRButton(3);}

bool readButtonState(int i) {
  bool pressed;
  unsigned long currentTime = millis();
  noInterrupts();
  pressed = buttonPressed[i];
  buttonPressed[i] = false;
  interrupts();
  if (pressed && ((currentTime - lastDebounceTimes[i]) > debounceDelay)) {
    lastDebounceTimes[i] = currentTime;
    return true;
  }
  return false;
}

void increaseScore() {
  score++;
}

void setButtonFlagsState(bool state) {
  for(int i = 0; i < NUM_LEDS; i++) {
    buttonPressed[i] = state;
  }
}

void showScore() {
  for (int i = 0; i < NUM_LEDS; i++) {
    disableInterrupt(buttonPins[i]);
  }
  setGreenLeds(LOW);
  digitalWrite(RED_PIN, HIGH);
  delay(2000);
  digitalWrite(RED_PIN, LOW);
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Game Over");
  lcd.setCursor(0, 1);
  lcd.print("Final Score: ");
  lcd.print(score);
  delay(10000);
  T1 = 10000;
  currentState = INIT;
  setButtonFlagsState(false);
  enableInterrupt(buttonPins[0], ISRButtonPin2, RISING);
  Timer1.start();
}