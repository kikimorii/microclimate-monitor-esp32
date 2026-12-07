
// #include <Arduino.h>
// #include <Wire.h>
// #include "melody.h"

// // Пины
// const int BUZZER_PIN = 23;
// const int BUTTON_PIN = 18;
// const int LED_PIN = 2;
// const int SDA_PIN = 21;
// const int SCL_PIN = 22;

// // Интервалы
// const unsigned long ledInterval = 500;
// const unsigned long serialInterval = 2000;

// // Таймеры
// unsigned long ledPreviousTime = 0;
// unsigned long serialPreviousTime = 0;

// // Состояния
// bool ledState = false;
// bool previousButtonState = HIGH;

// void setup() {
//     Serial.begin(115200);

//     pinMode(BUZZER_PIN, OUTPUT);
//     digitalWrite(BUZZER_PIN, HIGH);
//     pinMode(BUTTON_PIN, INPUT_PULLUP);
//     pinMode(LED_PIN, OUTPUT);
// }

// void loop() {
//     unsigned long currentTime = millis();

//     // Мигание светодиода
//     if (currentTime - ledPreviousTime >= ledInterval) {
//         ledState = !ledState;
//         digitalWrite(LED_PIN, ledState);

//         ledPreviousTime = currentTime;
//     }

//     // Вывод сообщения в Serial
//     if (currentTime - serialPreviousTime >= serialInterval) {
//         Serial.printf("Hello, ESP32!\n");

//         serialPreviousTime = currentTime;
//     }

//     // Проверка состояния кнопки
//     bool buttonState = digitalRead(BUTTON_PIN);

//     // Обнаружение нового нажатия
//     if (previousButtonState == HIGH && buttonState == LOW) {
//         startMelody(BUZZER_PIN);
//     }

//     previousButtonState = buttonState;

//     // Обновление состояния мелодии
//     updateMelody();
// }