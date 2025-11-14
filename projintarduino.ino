/* ******* SISTEMA DE REGA AUTOMÁTICA CULTIVA+ *******
    
    Versão Otimizada com:
    - Máquina de estados eficiente
    - Uso reduzido de memória (SRAM)
    - Processamento assíncrono (sem delay bloqueante)
    - Debounce de sensor melhorado
    - Código mais compacto e rápido
    
    *************************** */

#include <LiquidCrystal.h>

// ========== CONFIGURAÇÕES ==========
const int rs = 12, en = 11, d4 = 5, d5 = 4, d6 = 3, d7 = 2;
const int pinoSensor = A0;
const int pinoValvula = 10;
const int pinoLedStatus = 8;
const int pinoLedAlerta = 9;

const uint8_t LIMIAR_SECO = 74;
const uint8_t LIMIAR_MOLHADO = 90;
const uint8_t TEMPO_REGA = 50;
const uint16_t INTERVALO_MEDICAO = 5000;
const uint8_t NUM_LEITURAS = 10;
const uint32_t INTERVALO_MINIMO_REGA = 300000UL;

// ========== ESTADOS ==========
enum Estado : uint8_t {
  INIT,
  OK,
  REGA,
  MOLHADO,
  AGUARDANDO
};

// ========== VARIÁVEIS GLOBAIS ==========
LiquidCrystal lcd(rs, en, d4, d5, d6, d7);

uint8_t umidade = 0;
uint8_t historico[5] = {0};
uint8_t idxHist = 0;
Estado estado = INIT;
uint32_t tUltRega = 0;
uint32_t tUltMed = 0;
uint32_t tInicioRega = 0;
uint32_t tUltLed = 0;
bool regando = false;
bool ledState = false;

// ========== FUNÇÕES INLINE ==========
inline uint8_t lerSensor() {
  uint16_t soma = 0;
  for(uint8_t i = 0; i < NUM_LEITURAS; i++) {
    soma += analogRead(pinoSensor);
  }
  uint16_t media = soma / NUM_LEITURAS;
  return constrain(map(media, 1023, 0, 0, 100), 0, 100);
}

inline void setValvula(bool on) {
  digitalWrite(pinoValvula, on ? LOW : HIGH);
}

inline void setLeds(bool status, bool alerta) {
  digitalWrite(pinoLedStatus, status);
  digitalWrite(pinoLedAlerta, alerta);
}

void setup() {
  pinMode(pinoValvula, OUTPUT);
  pinMode(pinoLedStatus, OUTPUT);
  pinMode(pinoLedAlerta, OUTPUT);
  
  setValvula(false);
  
  Serial.begin(9600);
  lcd.begin(16, 2);
  
  // Tela inicial compacta
  lcd.print(F("   CULTIVA+"));
  lcd.setCursor(0, 1);
  lcd.print(F(" INICIANDO..."));
  
  // Animação rápida
  for(uint8_t i = 0; i < 3; i++) {
    setLeds(true, true);
    delay(200);
    setLeds(false, false);
    delay(200);
  }
  
  setLeds(true, false);
  delay(1000);
  lcd.clear();
  
  Serial.println(F("=== CULTIVA+ OK ==="));
  Serial.print(F("Seco<")); Serial.print(LIMIAR_SECO);
  Serial.print(F("% Molhado>")); Serial.print(LIMIAR_MOLHADO);
  Serial.println(F("%"));
  
  estado = OK;
}

void loop() {
  uint32_t agora = millis();
  
  // ========== PROCESSO DE REGA ASSÍNCRONO ==========
  if(regando) {
    if(agora - tInicioRega >= (TEMPO_REGA * 1000UL)) {
      setValvula(false);
      regando = false;
      tUltRega = agora;
      Serial.println(F(">>> REGA OK <<<"));
    }
    return; // Não faz outras operações durante rega
  }
  
  // ========== MEDIÇÃO PERIÓDICA ==========
  if(agora - tUltMed >= INTERVALO_MEDICAO) {
    tUltMed = agora;
    
    umidade = lerSensor();
    historico[idxHist] = umidade;
    idxHist = (idxHist + 1) % 5;
    
    // ========== MÁQUINA DE ESTADOS ==========
    bool podeRegar = (agora - tUltRega) > INTERVALO_MINIMO_REGA;
    
    if(umidade < LIMIAR_SECO && podeRegar) {
      estado = REGA;
      setValvula(true);
      regando = true;
      tInicioRega = agora;
      
      lcd.setCursor(0, 1);
      lcd.print(F("REGANDO        "));
      
    } else if(umidade > LIMIAR_MOLHADO) {
      estado = MOLHADO;
      
    } else if(umidade < LIMIAR_SECO && !podeRegar) {
      estado = AGUARDANDO;
      
    } else {
      estado = OK;
    }
    
    // ========== ATUALIZAR DISPLAY ==========
    lcd.setCursor(0, 0);
    lcd.print(F("CULTIVA+ "));
    
    // Umidade formatada
    if(umidade < 10) lcd.print(' ');
    if(umidade < 100) lcd.print(' ');
    lcd.print(umidade);
    lcd.print('%');
    
    // Mensagem de estado
    if(!regando) {
      lcd.setCursor(0, 1);
      switch(estado) {
        case MOLHADO:
          lcd.print(F("SOLO ENCHARCADO!"));
          break;
        case AGUARDANDO:
          lcd.print(F("Aguardando...  "));
          break;
        case OK:
          lcd.print(F("SOLO OK        "));
          break;
        default:
          lcd.print(F("MONITORANDO... "));
      }
    }
    
    // ========== LOG SERIAL COMPACTO ==========
    Serial.print(umidade);
    Serial.print(F("% | "));
    
    switch(estado) {
      case REGA: Serial.print(F("REG")); break;
      case MOLHADO: Serial.print(F("MOL")); break;
      case AGUARDANDO: Serial.print(F("AGU")); break;
      default: Serial.print(F("OK"));
    }
    
    Serial.print(F(" | H:"));
    for(uint8_t i = 0; i < 5; i++) {
      Serial.print(historico[i]);
      if(i < 4) Serial.print(',');
    }
    Serial.println();
  }
  
  // ========== ATUALIZAR LEDs (NÃO BLOQUEANTE) ==========
  if(agora - tUltLed >= 500) {
    tUltLed = agora;
    
    switch(estado) {
      case REGA:
        setLeds(true, false);
        break;
      case MOLHADO:
        setLeds(false, true);
        break;
      case OK:
        // Pisca lentamente
        ledState = !ledState;
        setLeds(ledState, false);
        break;
      default:
        setLeds(true, false);
    }
  }
}