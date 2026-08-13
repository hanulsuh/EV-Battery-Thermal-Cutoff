#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// 하드웨어 핀 할당
const int tempPin = A0;      // LM35 아날로그 온도 센서
const int relayPin = 8;      // 5V 릴레이 모듈 제어 신호 (IN 단자)
const int buzzerPin = 9;     // 경보용 수동 부저
const int greenLED = 6;      // 정상 충전 상태 표시
const int redLED = 7;        // 차단 및 위험 상태 표시

// I2C LCD 주소 설정 
LiquidCrystal_I2C lcd(0x27, 16, 2); 

// 제어 및 상태 변수
float currentTemp = 0.0;
float prevTemp = 0.0;
unsigned long previousMillis = 0;
const long interval = 2000;  // 2초(2000ms) 주기 센싱

// 제어 기준값 및 임계값 설정
const float MAX_TEMP = 80.0;            // 절대 위험 온도 임계값 (°C)
const float MAX_RATE_OF_CHANGE = 100.0; // 온도 변화율 임계값 (°C/2sec)

bool isCutOff = false; // 전력 차단 플래그

void setup() {
  Serial.begin(9600);
  
  // LCD 초기화
  lcd.init();
  lcd.backlight();
  
  // 핀 입출력 모드 설정
  pinMode(relayPin, OUTPUT);
  pinMode(buzzerPin, OUTPUT);
  pinMode(greenLED, OUTPUT);
  pinMode(redLED, OUTPUT);
  
  // 초기 상태 (정상 충전) : 전력 루프 연결 및 정상 구동 상태 표시
  digitalWrite(relayPin, HIGH); // 릴레이 ON (내부 스위치가 COM-NO 연결됨)
  digitalWrite(greenLED, HIGH);
  digitalWrite(redLED, LOW);
  
  // 시스템 부팅 화면 출력
  lcd.setCursor(0,0);
  lcd.print("Smart EV Charger");
  lcd.setCursor(0,1);
  lcd.print("System Ready...");
  delay(3000);
  lcd.clear();
}

void loop() {
  unsigned long currentMillis = millis();

  // 지정된 주기(2000ms)마다 센싱 및 제어 루프 실행
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis; 
    
    // 아날로그 데이터 수집 및 10회 이동 평균 필터 적용
    long sum = 0;
    for (int i = 0; i < 10; i++) {
      sum += analogRead(tempPin);
      delay(10); // 10ms 간격으로 총 10번 측정
    }

    // 센서 값을 전압 및 섭씨온도로 변환
    float avgSensorValue = sum / 10.0; // 10번 측정한 값의 평균을 구함
    float voltage = avgSensorValue * (5.0 / 1024.0);
    currentTemp = voltage * 100.0;

    // 초기값 점프 방지
    if (prevTemp == 0.0) {
      prevTemp = currentTemp; 
    }
    
    // 엑셀용 CSV 데이터 출력 (시간, 온도)
    Serial.print(currentMillis / 1000.0); // 밀리초를 초(s) 단위로 변환
    Serial.print(",");                    // 엑셀에서 열을 분리하기 위한 쉼표
    Serial.println(currentTemp);          // 온도 출력 후 줄바꿈

    // 릴레이가 차단된 상태면 온도만 갱신하고 제어 로직은 건너뜀
    if (isCutOff) {
      lcd.setCursor(0, 0);
      lcd.print("Temp: "); 
      lcd.print(currentTemp, 1); 
      lcd.print("C    "); 
      return; 
    }

    // 단위 시간당 온도 변화율(미분값) 산출
    float tempChangeRate = currentTemp - prevTemp;
    
    // 정상 상태 LCD 출력
    lcd.setCursor(0, 0);
    lcd.print("Temp: ");
    lcd.print(currentTemp, 1);
    lcd.print("C   ");
    lcd.setCursor(0, 1);
    lcd.print("Status: Charging");

    // 열폭주 판단 (초기 5초 무시 적용) 
    if (currentMillis > 5000) { 
      // 이중 감지 로직: 온도 또는 온도 변화율 초과 여부 검사
      if (currentTemp >= MAX_TEMP || tempChangeRate >= MAX_RATE_OF_CHANGE) {
        triggerThermalRunaway(); 
      }
    }
    
    // 다음 주기를 위한 이전 온도 데이터 갱신
    prevTemp = currentTemp;
  }
}

// 위험 감지 시 긴급 차단 함수
void triggerThermalRunaway() {
  isCutOff = true; 
  
  // 물리적 전력 격리 (릴레이 OFF -> COM과 NO 연결 해제)
  digitalWrite(relayPin, LOW);  
  
  // 시청각 알람 작동
  digitalWrite(greenLED, LOW);
  digitalWrite(redLED, HIGH);
  tone(buzzerPin, 1500); 
  
  // LCD 위험 상태 출력
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("WARNING: DANGER!");
  lcd.setCursor(0, 1);
  lcd.print("POWER CUT-OFF!!");
}