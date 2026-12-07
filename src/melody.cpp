#include "melody.h"
#include <Arduino.h>

const int NOTE_E4 = 330;
const int NOTE_A4 = 440;
const int NOTE_C5 = 523;
const int NOTE_D5 = 587;
const int NOTE_E5 = 659;
const int NOTE_F5 = 698;
const int NOTE_A5 = 880;

const int BPM = 95;
const int QUARTER = 60000 / BPM;
const int EIGHTH = QUARTER / 2;
const int SIXTEENTH = QUARTER / 4;

const int melody[] = {
    0, NOTE_E4, NOTE_A5, NOTE_F5,
    NOTE_E5, NOTE_F5, NOTE_E5, NOTE_D5,
    NOTE_E5, NOTE_E5,
    0, NOTE_C5,
    NOTE_D5, NOTE_C5, NOTE_D5,
    NOTE_E5, NOTE_A4,
    NOTE_D5, NOTE_C5, NOTE_A4
};

const int durations[] = {
    EIGHTH, EIGHTH, EIGHTH, EIGHTH,
    SIXTEENTH, SIXTEENTH,
    SIXTEENTH, SIXTEENTH,
    EIGHTH, EIGHTH,
    EIGHTH, EIGHTH,
    SIXTEENTH, SIXTEENTH, EIGHTH,
    EIGHTH, EIGHTH,
    EIGHTH, SIXTEENTH, SIXTEENTH
};

const int NOTE_COUNT = sizeof(melody) / sizeof(melody[0]);
static_assert(NOTE_COUNT == sizeof(durations) / sizeof(durations[0]),
              "Melody and durations must have equal lengths");

static bool isPlaying = false;
static int currentNote = 0;
static unsigned long noteStartTime = 0;
static int buzzerPin = -1;
static bool noteIsSounding = false;

static void stopNote() {
    noTone(buzzerPin);
    digitalWrite(buzzerPin, HIGH);
    noteIsSounding = false;
}

static void startNote() {
    noteStartTime = millis();
    noteIsSounding = false;

    if (melody[currentNote] != 0) {
        tone(buzzerPin, melody[currentNote]);
        noteIsSounding = true;
    } else {
        stopNote();
    }
}

void startMelody(int pin) {
    if (isPlaying) return;
    buzzerPin = pin;
    currentNote = 0;
    isPlaying = true;
    startNote();
}

void stopMelody() {
    if (!isPlaying) return;
    stopNote();
    isPlaying = false;
    currentNote = 0;
}

void updateMelody() {
    if (!isPlaying) return;

    unsigned long elapsedTime = millis() - noteStartTime;
    int duration = durations[currentNote];

    if (noteIsSounding && elapsedTime >= duration * 9 / 10) {
        stopNote();
    }

    if (elapsedTime >= duration) {
        currentNote = (currentNote + 1) % NOTE_COUNT;
        startNote();
    }
}
