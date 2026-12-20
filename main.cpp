#include <Arduino.h>

#define ledPin 6
#define ECG A0
#define buzzerPin 8

const unsigned long calibrationDuration = 1000;
const unsigned long sampleIntervalMicros = 10000;
const unsigned long refractoryPeriod = 600;
const unsigned long heartbeatPulseDuration = 80;
const unsigned int readsPerBpmWindow = 600;

int beatThreshold = 10;
int beatPolarity = 1;
int calibrationMin = 1023;
int calibrationMax = 0;
int previousDeviation = 0;
int olderDeviation = 0;
long calibrationSum = 0;
unsigned int calibrationSamples = 0;
unsigned int bpmWindowReads = 0;
unsigned int beatsInBpmWindow = 0;
float baseline = 0;
bool calibrated = false;
bool ledPulseActive = false;
unsigned long lastHeartbeat = 0;
unsigned long ledPulseStarted = 0;
unsigned long calibrationStarted = 0;
unsigned long lastSampleMicros = 0;
unsigned long bpmWindowStarted = 0;

void setup()
{
  pinMode(ledPin, OUTPUT);
  digitalWrite(ledPin, HIGH);
  pinMode(buzzerPin, OUTPUT);

  Serial.begin(115200);
  calibrationStarted = millis();
  lastSampleMicros = micros();
}

void loop()
{
  unsigned long sampleTime = micros();
  if (sampleTime - lastSampleMicros < sampleIntervalMicros)
  {
    return;
  }
  lastSampleMicros = sampleTime;

  int ecgValue = analogRead(ECG);
  unsigned long now = millis();

  if (!calibrated)
  {
    calibrationSum += ecgValue;
    calibrationSamples++;

    if (ecgValue < calibrationMin)
    {
      calibrationMin = ecgValue;
    }
    if (ecgValue > calibrationMax)
    {
      calibrationMax = ecgValue;
    }

    if (now - calibrationStarted >= calibrationDuration)
    {
      baseline = (float)calibrationSum / calibrationSamples;
      int positiveExcursion = calibrationMax - (int)baseline;
      int negativeExcursion = (int)baseline - calibrationMin;
      beatPolarity = positiveExcursion >= negativeExcursion ? 1 : -1;
      int dominantExcursion = positiveExcursion >= negativeExcursion
                                  ? positiveExcursion
                                  : negativeExcursion;
      beatThreshold = (dominantExcursion * 7) / 10;
      if (beatThreshold < 10)
      {
        beatThreshold = 10;
      }
      calibrated = true;
      bpmWindowStarted = now;
    }
  }

  if (calibrated)
  {
    baseline += (ecgValue - baseline) / 64.0f;
    int deviation = (ecgValue - (int)baseline) * beatPolarity;
    if (deviation < 0)
    {
      deviation = 0;
    }

    bool isRPeak = previousDeviation > olderDeviation &&
                   previousDeviation >= deviation &&
                   previousDeviation >= beatThreshold;

    if (isRPeak &&
        (lastHeartbeat == 0 || now - lastHeartbeat >= refractoryPeriod))
    {
      digitalWrite(ledPin, LOW);
      tone(buzzerPin, 1000, heartbeatPulseDuration);
      lastHeartbeat = now;
      ledPulseStarted = now;
      ledPulseActive = true;
      beatsInBpmWindow++;
    }

    olderDeviation = previousDeviation;
    previousDeviation = deviation;

    bpmWindowReads++;
    if (bpmWindowReads >= readsPerBpmWindow)
    {
      unsigned long elapsed = now - bpmWindowStarted;
      unsigned long bpm = elapsed > 0
                              ? (unsigned long)beatsInBpmWindow * 60000UL / elapsed
                              : 0;
      Serial.print("BPM:");
      Serial.println(bpm);
      bpmWindowReads = 0;
      beatsInBpmWindow = 0;
      bpmWindowStarted = now;
    }
  }

  if (ledPulseActive && now - ledPulseStarted >= heartbeatPulseDuration)
  {
    digitalWrite(ledPin, HIGH);
    ledPulseActive = false;
  }
}
