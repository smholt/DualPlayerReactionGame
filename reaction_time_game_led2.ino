/* reaction_time_game_led2.ino by Svein-Martin Holt, www.platelayer.com january 2026

  Dual Player Reaction Game, just for fun!

  Description:
  A two-player reaction game using NeoPixel LED strips, an OLED display, buttons, and a buzzer.
  Players press their button as fast as possible when "GO!" appears. The fastest player wins,
  and the reaction time is displayed on the OLED.
  
  More info can be found on my homepage: http://www.platelayer.com/dual-player-reaction-game.aspx

  The software can be found here: https://github.com/smholt/DualPlayerReactionGame 

  Connections / Pinout:
  - Left NeoPixel strip  (16 LEDs): Pin 4
  - Right NeoPixel strip (16 LEDs): Pin 5
  - Left button: Pin 10 (INPUT_PULLUP)
  - Right button: Pin 8 (INPUT_PULLUP)
  - Reset button: Pin 9 (INPUT_PULLUP)
  - Buzzer: Pin 6
  - Onboard LED: Pin 13
  - SSD1306 OLED (I2C 128x64): SDA/SCL pins (address 0x3C)

  Libraries required:
  - Adafruit_NeoPixel
  - SSD1306Ascii
  - SSD1306AsciiAvrI2c

  The original idea came from https://projecthub.arduino.cc/Westpol/reaction-time-game-846789
  Thank you to "Westpol".
  
  I added the OLED-display and the LED-strips. ChatGpt is also a great tool to enhance and create code. Thank you.
  
  Have fun.
*/

#include <Adafruit_NeoPixel.h>
#include "SSD1306Ascii.h"
#include "SSD1306AsciiAvrI2c.h"

/******** OLED ********/
// I2C address for the OLED display
#define I2C_ADDRESS 0x3C

// OLED object using lightweight ASCII library
SSD1306AsciiAvrI2c oled;

/******** LED ********/
// Number of LEDs per strip
#define LEDS 16

// Output pins for left and right LED strips
#define PIN_LEFT 4
#define PIN_RIGHT 5

// NeoPixel objects for both sides
Adafruit_NeoPixel stripLeft(LEDS, PIN_LEFT, NEO_GRB + NEO_KHZ800);
Adafruit_NeoPixel stripRight(LEDS, PIN_RIGHT, NEO_GRB + NEO_KHZ800);

/******** IO ********/
// Button inputs
#define BTN_LEFT 10
#define BTN_RIGHT 8
#define BTN_RESET 9

// Buzzer and onboard LED
#define BUZZER 6
#define LED_ONBOARD 13

/******** GAME STATE ********/
// Game states
// IDLE    = idle/demo mode
// WAITING = random delay before start
// READY   = waiting for player reaction
// RESULT  = show winner
enum GameState : byte { IDLE, WAITING, READY, RESULT };
GameState gameState = IDLE;

/******** TIMING ********/
// Current time (millis)
unsigned long now;

// Time when the game should start
unsigned long waitUntil;

// Time when reaction measurement starts
unsigned long reactionStart;

// Timers for LED effects
unsigned long fxTimerRainbow = 0;
unsigned long fxTimerSparkle = 0;

// Buzzer timer
unsigned long buzzerTimer = 0;

// OLED message timing
unsigned long msgTimer = 0;
const unsigned long msgDuration = 5000;

// Result display timing
unsigned long resultTimer = 0;
const unsigned long resultDuration = 5000;

// Measured reaction time in milliseconds
unsigned long reactionTime = 0;

// IDLE LED show timing
unsigned long idleTimer = 0;

// Two moving light positions
byte idlePos1 = 0;
byte idlePos2 = LEDS / 2;

/******** FX DATA ********/
// Rainbow color wheel position
byte rainbowPos;

// Winning color for sparkle effect
uint32_t winColor;

// True if left player wins
bool leftWinner;

// Used to control OLED message display
bool msgDisplayed = false;

/******** COLOR WHEEL ********/
// Generates smooth rainbow colors
uint32_t wheel(byte p) {
  p = 255 - p;
  if (p < 85) return stripLeft.Color(255 - p * 3, 0, p * 3);
  if (p < 170) return stripLeft.Color(0, (p - 85) * 3, 255 - (p - 85) * 3);
  return stripLeft.Color((p - 170) * 3, 255 - (p - 170) * 3, 0);
}

/******** RAINBOW FX ********/
// Moving rainbow effect on both LED strips
void rainbowFX(unsigned long &timer) {
  if (millis() - timer > 50) {
    timer = millis();
    for (byte i = 0; i < LEDS; i++) {
      uint32_t c = wheel(rainbowPos + i * 8);
      stripLeft.setPixelColor(i, c);
      stripRight.setPixelColor(i, c);
    }
    stripLeft.show();
    stripRight.show();
    rainbowPos++;
  }
}

/******** SPARKLE WIN ********/
// Sparkle effect for the winning LED strip
void sparkleFX(Adafruit_NeoPixel &s, unsigned long &timer) {
  if (millis() - timer > 90) {
    timer = millis();
    s.clear();
    for (byte i = 0; i < LEDS; i++)
      if (random(10) > 6) s.setPixelColor(i, winColor);
    s.show();
  }
}

/******** IDLE LED-SHOW ********/
// Idle animation with two moving lights in opposite directions
void idleShow() {
  if (millis() - idleTimer > 120) {  // Animation speed
    idleTimer = millis();
    stripLeft.clear();
    stripRight.clear();

    // Calculate smoothly changing colors
    uint32_t color1 = wheel((idlePos1 * 16) % 255);
    uint32_t color2 = wheel((idlePos2 * 16) % 255);

    // Set LEDs on left strip
    stripLeft.setPixelColor(idlePos1, color1);
    stripLeft.setPixelColor(idlePos2, color2);

    // Set LEDs on right strip (mirrored direction)
    stripRight.setPixelColor(LEDS - 1 - idlePos1, color1);
    stripRight.setPixelColor(LEDS - 1 - idlePos2, color2);

    stripLeft.show();
    stripRight.show();

    // Advance positions
    idlePos1++;
    idlePos2++;
    if (idlePos1 >= LEDS) idlePos1 = 0;
    if (idlePos2 >= LEDS) idlePos2 = 0;
  }
}

/******** SETUP ********/
void setup() {
  // Configure buttons with internal pullups
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_RESET, INPUT_PULLUP);

  // Configure outputs
  pinMode(BUZZER, OUTPUT);
  pinMode(LED_ONBOARD, OUTPUT);

  // Initialize LED strips
  stripLeft.begin();
  stripRight.begin();
  stripLeft.setBrightness(80);
  stripRight.setBrightness(80);
  stripLeft.show();
  stripRight.show();

  // Seed random generator
  randomSeed(analogRead(A0));

  // Initialize timers
  fxTimerRainbow = millis();
  fxTimerSparkle = millis();
  idleTimer = millis();
  msgTimer = millis();

  // Startup message on OLED
  oled.begin(&Adafruit128x64, I2C_ADDRESS);
  oled.setFont(Adafruit5x7);
  oled.set2X();
  oled.clear();
  oled.print("Press Reset\nTo Start");
  msgDisplayed = true;
}

/******** LOOP ********/
void loop() {
  now = millis();

  /******** IDLE STATE ********/
  if (gameState == IDLE) {
    idleShow();

    // Display start message
    if (!msgDisplayed && now - msgTimer >= 0) {
      oled.clear();
      oled.print("Press Reset\nTo Start");
      msgDisplayed = true;
      msgTimer = now;
    }

    // Hide message after timeout
    if (msgDisplayed && now - msgTimer > msgDuration) msgDisplayed = false;

    // Only reset button starts a new game
    if (!digitalRead(BTN_RESET)) {
      waitUntil = now + random(2000, 5000);
      oled.clear();
      oled.print("Wait...");
      gameState = WAITING;
      fxTimerRainbow = now;
    }
  }

  /******** WAITING STATE ********/
  else if (gameState == WAITING) {
    rainbowFX(fxTimerRainbow);

    // When random delay expires
    if (now >= waitUntil) {
      tone(BUZZER, 3000);
      buzzerTimer = now + 3000;
      digitalWrite(LED_ONBOARD, HIGH);
      reactionStart = now;
      oled.clear();
      oled.print("GO!");
      gameState = READY;
    }
  }

  /******** READY STATE ********/
  else if (gameState == READY) {
    rainbowFX(fxTimerRainbow);

    // Left player pressed first
    if (!digitalRead(BTN_LEFT)) {
      leftWinner = true;
      winColor = stripLeft.Color(random(80,255), random(80,255), random(80,255));
      reactionTime = now - reactionStart;
      oled.clear();
      oled.print("Left Wins\n");
      oled.println("Reaction: ");
      oled.print(reactionTime);
      oled.print(" ms");
      gameState = RESULT;
      buzzerTimer = now + 3000;
      resultTimer = now;
    }

    // Right player pressed first
    if (!digitalRead(BTN_RIGHT)) {
      leftWinner = false;
      winColor = stripRight.Color(random(80,255), random(80,255), random(80,255));
      reactionTime = now - reactionStart;
      oled.clear();
      oled.print("Right Wins\n");
      oled.println("Reaction: ");
      oled.print(reactionTime);
      oled.print(" ms");
      gameState = RESULT;
      buzzerTimer = now + 3000;
      resultTimer = now;
    }
  }

  /******** RESULT STATE ********/
  else if (gameState == RESULT) {
    // Sparkle effect on winning side
    if (leftWinner) sparkleFX(stripLeft, fxTimerSparkle);
    else sparkleFX(stripRight, fxTimerSparkle);

    // Stop buzzer after timeout
    if (now >= buzzerTimer) {
      noTone(BUZZER);
      digitalWrite(LED_ONBOARD, LOW);
    }

    // Return to idle after result display
    if (now - resultTimer >= resultDuration) {
      stripLeft.clear();
      stripRight.clear();
      stripLeft.show();
      stripRight.show();

      gameState = IDLE;
      msgTimer = now;
      msgDisplayed = false;
      idleTimer = now;
      idlePos1 = 0;
      idlePos2 = LEDS / 2;
    }
  }
}
