#include <Wire.h>
#include <Adafruit_NeoPixel.h>
#include "Font5x7.h"
#include "Sprites.h"

// ==================================================
// State and mode types
// ==================================================

enum class MotionLevel {
  Normal,
  LightShake,
  StrongShake
};

enum class DisplayMode {
  Pet,
  Dog,
  Support
};

enum class PetState {
  Happy,
  Surprised,
  Annoyed,
  Sleeping
};

// ==================================================
// Configuration
// ==================================================

// LED matrix
const int LED_PIN = 14;
const int LED_COUNT = 64;
const uint32_t DOG_COLOR = 0xE8B675;
const uint32_t PET_COLOR = (206 << 16) | (66 << 8) | 245;
const uint32_t ANNOYED_COLOR = 0xF472B6;
const uint32_t SLEEPING_COLOR = 0xA78BFA;

// Accelerometer
const int SDA_PIN = 11;
const int SCL_PIN = 12;
const uint8_t SENSOR_ADDRESS = 0x6B;
const uint8_t WHO_AM_I = 0x00;
const uint8_t EXPECTED_ID = 0x05;
const uint8_t CTRL1 = 0x02;
const uint8_t CTRL2 = 0x03;
const uint8_t CTRL3 = 0x04;
const uint8_t CTRL7 = 0x08;
const uint8_t SETTING_CODE = 0x23;
const uint8_t AX_L = 0x35;
const uint8_t AX_H = 0x36;
const uint8_t AY_L = 0x37;
const uint8_t AY_H = 0x38;
const uint8_t AZ_L = 0x39;
const uint8_t AZ_H = 0x3A;
const unsigned long ACCELERATION_INTERVAL = 20;

// Motion and gesture thresholds
const float LIGHT_SHAKE_THRESHOLD = 2.1f;
const float STRONG_SHAKE_THRESHOLD = 4.0f;
const int16_t RIGHT_TILT_THRESHOLD = 2000;
const int16_t NEUTRAL_THRESHOLD = 500;
const float TILT_MIN_ACCELERATION = 0.8f;
const float TILT_MAX_ACCELERATION = 1.2f;
const unsigned long TILT_CONFIRMATION_TIME = 200;
const float ACTIVITY_THRESHOLD = 0.2f;

// Pet timing
const unsigned long SURPRISED_DURATION = 2000;
const unsigned long ANNOYED_DURATION = 3000;
const unsigned long SLEEP_TIMEOUT = 15UL * 60 * 1000;
const unsigned long BLINK_INTERVAL = 3000;
const unsigned long BLINK_DURATION = 200;

// Support text
const char *supportText = "YOU'RE ENOUGH";
const unsigned long SCROLL_INTERVAL = 120;

// ==================================================
// Runtime variables
// ==================================================

// Accelerometer and gestures
unsigned long previousAccelerationTime = 0;
bool isSensorInitialized = false;
bool isRightTilted = false;       //наклон подтвержден, повторная регистрация заблокирована
unsigned long tiltStartTime = 0;  // время начала подтверждения наклона
bool isTiltPending = false;       //предполагаемый наклон
int16_t referenceAx = 0;
int16_t referenceAy = 0;
int16_t referenceAz = 0;
bool isReferenceInitialized = false;

// Display mode and pet state
DisplayMode currentMode = DisplayMode::Pet;
PetState currentState = PetState::Happy;
unsigned long stateStartTime = 0;
unsigned long lastInteractionTime = 0;

// Blink animation
unsigned long previousBlinkTime = 0;
bool isBlinking = false;

// Text scrolling
unsigned long previousScrollTime = 0;
int textOffsetX = 8;

Adafruit_NeoPixel matrix(
  LED_COUNT,
  LED_PIN,
  NEO_RGB + NEO_KHZ800);

// ==================================================
// Matrix graphics
// ==================================================

int8_t getPixelIndex(int x, int y) {
  if ((x < 0) || (y < 0)) return -1;
  if ((x >= 8) || (y >= 8)) return -1;

  int8_t numberPixel = (7 - x) + (7 - y) * 8;
  return numberPixel;
}

void drawPixel(int x, int y, uint32_t color) {
  int8_t numberPixel = getPixelIndex(x, y);
  if (numberPixel == -1) return;

  matrix.setPixelColor(numberPixel, color);
}

void clearMatrix() {
  matrix.clear();
  matrix.show();
}

void drawImage(const uint8_t image[8][8], uint32_t color) {
  for (int i = 0; i < 8; i++)
    for (int j = 0; j < 8; j++) {
      if (image[i][j] == 1) {
        drawPixel(j, i, color);
      } else drawPixel(j, i, (0 << 16 | 0 << 8 | 0));
    }
}

// ==================================================
// Text rendering and scrolling
// ==================================================

bool isPixelSet(uint8_t row, int x) {
  if ((x < 0) || (x > 4)) return false;
  uint8_t mask = 1 << (4 - x);

  return (row & mask) == mask;
}

void drawCharacter(const uint8_t character[7], int offsetX, int offsetY, uint32_t color) {
  for (int i = 0; i < 7; i++)
    for (int j = 0; j < 5; j++) {
      if (isPixelSet(character[i], j)) drawPixel(j + offsetX, i + offsetY, color);
    }
}

void drawLetter(char symbol, int offsetX, int offsetY, uint32_t color) {

  switch (symbol) {
    case '!':
      drawCharacter(exclamationMark, offsetX, offsetY, color);
      break;
    case '\'':
      drawCharacter(apostrophe, offsetX, offsetY, color);
      break;
    case ' ':
      drawCharacter(space, offsetX, offsetY, color);
      break;
    default:
      int index = symbol - 'A';
      if ((index >= 0) && (index < sizeof(font) / sizeof(font[0])))
        drawCharacter(font[index], offsetX, offsetY, color);
      break;
  }
}

void drawText(const char *text, int offsetX, int offsetY, uint32_t color) {
  int i = 0;
  char currentChar = text[i];
  while (currentChar != '\0') {
    drawLetter(currentChar, offsetX + 6 * i, offsetY, color);
    i++;
    currentChar = text[i];
  }
}

int getTextWidth(const char *text) {
  int length = strlen(text);
  if (length == 0) return 0;
  return 6 * length - 1;
}

void updateScrollingText() {
  unsigned long currentTime = millis();
  int length = getTextWidth(supportText);

  if ((currentTime - previousScrollTime) < SCROLL_INTERVAL) return;

  previousScrollTime = currentTime;
  textOffsetX--;
  if (textOffsetX < -length + 1) textOffsetX = 8;

  matrix.clear();
  drawText(supportText, textOffsetX, 0, PET_COLOR);
  matrix.show();
}

// ==================================================
// Accelerometer (QMI8658)
// ==================================================

int readRegister(uint8_t reg) {
  Wire.beginTransmission(SENSOR_ADDRESS);
  Wire.write(reg);

  if (Wire.endTransmission(false) != 0) {
    return -1;
  }

  if (Wire.requestFrom(SENSOR_ADDRESS, 1) != 1) {
    return -1;
  }

  return Wire.read();
}

bool writeRegister(uint8_t reg, uint8_t setting) {
  Wire.beginTransmission(SENSOR_ADDRESS);
  Wire.write(reg);
  Wire.write(setting);

  if (Wire.endTransmission() != 0) {
    return false;
  }

  return true;
}

bool writeAndCheckRegister(uint8_t reg, uint8_t setting) {
  bool resultWrite = writeRegister(reg, setting);
  if (!resultWrite) {
    Serial.print("Write failed for register ");
    Serial.println(reg);
    return false;
  }

  int resultRead = readRegister(reg);
  if (resultRead != setting) {
    Serial.print("wrong setting");
    Serial.println(reg);
    return false;
  }

  return true;
}

void combineBytes(uint8_t low, uint8_t high, int16_t &result) {
  result = static_cast<int16_t>((high << 8) | low);
}

bool readAcceleration(int16_t &ax, int16_t &ay, int16_t &az) {
  int16_t low;
  int16_t high;

  Wire.beginTransmission(SENSOR_ADDRESS);
  Wire.write(AX_L);
  if (Wire.endTransmission(false) == 0) {
    if (Wire.requestFrom(SENSOR_ADDRESS, 6) == 6) {
      low = Wire.read();
      high = Wire.read();
      combineBytes(low, high, ax);

      low = Wire.read();
      high = Wire.read();
      combineBytes(low, high, ay);

      low = Wire.read();
      high = Wire.read();
      combineBytes(low, high, az);

      return true;
    }
  }

  return false;
}

float calculateAccelerationMagnitude(int16_t ax, int16_t ay, int16_t az) {
  float x = static_cast<float>(ax);
  float y = static_cast<float>(ay);
  float z = static_cast<float>(az);
  float result = sqrtf(x * x + y * y + z * z) / 4096;

  return result;
}

// ==================================================
// Motion and gesture detection
// ==================================================

MotionLevel detectMotion(float acceleration) {
  if (acceleration < LIGHT_SHAKE_THRESHOLD) return MotionLevel::Normal;
  else if (acceleration < STRONG_SHAKE_THRESHOLD)
    return MotionLevel::LightShake;
  else return MotionLevel::StrongShake;
}

bool detectRightTilt(int16_t ay, float acceleration) {
  // isTiltDetected - текущее измерение соответствует условиям наклона
  // isTiltPending - начали ожидать подтверждения
  // isRightTilted - жест уже подтвержден
  bool isAccelerationValid =
    (acceleration >= TILT_MIN_ACCELERATION) && (acceleration <= TILT_MAX_ACCELERATION);
  bool isTiltDetected = (ay >= RIGHT_TILT_THRESHOLD) && isAccelerationValid;

  if (isTiltDetected && !isRightTilted) {
    if (!isTiltPending) {
      tiltStartTime = millis();
      isTiltPending = true;
    } else {
      if ((millis() - tiltStartTime) >= TILT_CONFIRMATION_TIME) {
        isTiltPending = false;
        isRightTilted = true;
        return true;
      }
    }
  } else {
    isTiltPending = false;
  }

  if ((ay >= -NEUTRAL_THRESHOLD) && (ay <= NEUTRAL_THRESHOLD) && isAccelerationValid) {
    isRightTilted = false;
  }

  return false;
}

float calculateAccelerationDifference(int16_t ax, int16_t ay, int16_t az) {
  float deltaAX = referenceAx - ax;
  float deltaAY = referenceAy - ay;
  float deltaAZ = referenceAz - az;

  float difference = sqrtf(deltaAX * deltaAX + deltaAY * deltaAY + deltaAZ * deltaAZ) / 4096.0f;

  return difference;
}

bool detectActivity(int16_t ax, int16_t ay, int16_t az) {
  float difference = calculateAccelerationDifference(ax, ay, az);
  if (difference >= ACTIVITY_THRESHOLD) {
    referenceAx = ax;
    referenceAy = ay;
    referenceAz = az;
    return true;
  } else return false;
}

// ==================================================
// Pet behavior
// ==================================================

void drawPetState() {
  switch (currentState) {
    case (PetState::Happy):
      drawImage(jolly_face, PET_COLOR);
      break;
    case (PetState::Surprised):
      drawImage(surprised_face, PET_COLOR);
      break;
    case (PetState::Annoyed):
      drawImage(annoyed_face, ANNOYED_COLOR);
      break;
    case (PetState::Sleeping):
      drawImage(sleeping_face, SLEEPING_COLOR);
      break;
  }
}

void changeState(PetState newState) {
  PetState previousState = currentState;

  currentState = newState;
  stateStartTime = millis();
  isBlinking = false;
  previousBlinkTime = millis();
  switch (newState) {
    case (PetState::Surprised):
      Serial.println("Surprised");
      break;
    case (PetState::Annoyed):
      Serial.println("Annoyed");
      break;
    case (PetState::Happy):
      Serial.println("Happy");
      break;
    case (PetState::Sleeping):
      Serial.println("Sleeping");
      break;
  }

  if (currentState == PetState::Sleeping) {
    drawPetState();
    matrix.show();
  } else if (previousState == PetState::Sleeping) {
    changeMode(currentMode);
  } else if (currentMode == DisplayMode::Pet) {
    drawPetState();
    matrix.show();
  }
}

void handleMotion(MotionLevel motion) {
  switch (motion) {
    case (MotionLevel::Normal):
      break;
    case (MotionLevel::StrongShake):
      lastInteractionTime = millis();
      changeState(PetState::Annoyed);
      break;
    case (MotionLevel::LightShake):
      lastInteractionTime = millis();
      if (currentState != PetState::Annoyed) changeState(PetState::Surprised);
      break;
  }
}

void updateState() {
  unsigned long currentTime = millis();

  if ((currentState == PetState::Surprised) && ((currentTime - stateStartTime) >= SURPRISED_DURATION)) {
    changeState(PetState::Happy);
  }

  if ((currentState == PetState::Annoyed) && ((currentTime - stateStartTime) >= ANNOYED_DURATION)) {
    changeState(PetState::Happy);
  }

  if ((currentState != PetState::Sleeping) && ((currentTime - lastInteractionTime) >= SLEEP_TIMEOUT)) {
    changeState(PetState::Sleeping);
  }
}

void handleInteraction() {
  lastInteractionTime = millis();
  if (currentState == PetState::Sleeping) changeState(PetState::Happy);
}

void updateBlink() {
  unsigned long currentTime = millis();
  if ((currentMode == DisplayMode::Pet) && (currentState == PetState::Happy)) {
    if (!isBlinking && (currentTime - previousBlinkTime >= BLINK_INTERVAL)) {
      drawImage(blink_face, PET_COLOR);
      matrix.show();
      isBlinking = true;
      previousBlinkTime = millis();
    } else if (isBlinking && (currentTime - previousBlinkTime >= BLINK_DURATION)) {
      drawImage(jolly_face, PET_COLOR);
      matrix.show();
      isBlinking = false;
      previousBlinkTime = millis();
    }
  } else return;
}

// ==================================================
// Display modes
// ==================================================

void changeMode(DisplayMode newMode) {
  matrix.clear();
  isBlinking = false;
  previousBlinkTime = millis();
  currentMode = newMode;

  if (currentState == PetState::Sleeping) {
    drawPetState();
    matrix.show();
    return;
  }

  switch (newMode) {
    case (DisplayMode::Pet):
      drawPetState();
      break;
    case (DisplayMode::Dog):
      drawImage(dog_face, DOG_COLOR);
      break;
    case (DisplayMode::Support):
      textOffsetX = 8;
      previousScrollTime = millis();
      break;
  }
  matrix.show();
}

void switchMode() {
  switch (currentMode) {
    case DisplayMode::Pet:
      changeMode(DisplayMode::Dog);
      break;
    case DisplayMode::Dog:
      changeMode(DisplayMode::Support);
      break;
    case DisplayMode::Support:
      changeMode(DisplayMode::Pet);
      break;
  }
}

// ==================================================
// Main program
// ==================================================

void setup() {
  matrix.begin();
  matrix.setBrightness(1);
  clearMatrix();
  Serial.begin(115200);

  changeMode(currentMode);
  lastInteractionTime = millis();

  delay(2000);
  Wire.begin(SDA_PIN, SCL_PIN);

  int sensorID = readRegister(WHO_AM_I);

  if (sensorID == -1) {
    Serial.println("Sensor read error");
    return;
  }

  if (sensorID != EXPECTED_ID) {
    Serial.println("Unexpected sensor ID");
    return;
  }

  Serial.println("QMI8658 detected successfully!");

  bool resultOffSensor = writeAndCheckRegister(CTRL7, 0x00);
  if (!resultOffSensor) {
    Serial.println("Sensor initialization failed");
    return;
  }

  bool resultSetInterface = writeAndCheckRegister(CTRL1, 0x40);
  if (!resultSetInterface) {
    Serial.println("Sensor initialization failed");
    return;
  }

  bool resultWrite = writeAndCheckRegister(CTRL2, SETTING_CODE);
  if (!resultWrite) {
    Serial.println("Sensor initialization failed");
    return;
  }

  bool resultOnSensor = writeAndCheckRegister(CTRL7, 0x01);
  if (!resultOnSensor) {
    Serial.println("Sensor initialization failed");
    return;
  }
  isSensorInitialized = true;

  Serial.println("Scan completed.");
}

void loop() {
  int16_t ax;
  int16_t ay;
  int16_t az;
  float acceleration = 0;

  unsigned long currentTime = millis();

  if (isSensorInitialized && (currentTime - previousAccelerationTime >= ACCELERATION_INTERVAL)) {
    previousAccelerationTime = currentTime;
    if (readAcceleration(ax, ay, az)) {
      acceleration = calculateAccelerationMagnitude(ax, ay, az);

      //для обнаружения обычного движения

      if (!isReferenceInitialized) {
        referenceAx = ax;
        referenceAy = ay;
        referenceAz = az;
        isReferenceInitialized = true;
      } else {
        if (detectActivity(ax, ay, az)) {
          handleInteraction();
        }

        //для определения наклона
        if (detectRightTilt(ay, acceleration)) {
          handleInteraction();
          switchMode();
        }
      }

      handleMotion(detectMotion(acceleration));
    }
  }

  updateState();
  updateBlink();

  if ((currentMode == DisplayMode::Support) && (currentState != PetState::Sleeping)) {
    updateScrollingText();
  }
}
