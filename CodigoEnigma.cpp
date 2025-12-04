#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>

// ==========================================
// 1. CONFIGURACIÓN
// ==========================================
const char* ssid = "";            
const char* password = "";      

// Tu Token y el ID del GRUPO
const String token = ""; 
const String id_Grupo = "";  

WiFiClientSecure client;
UniversalTelegramBot bot(token, client);

// ==========================================
// 2. LOGICA ENIGMA (Igual que antes)
// ==========================================
struct RotorDef { const char* wiring; char notch; char startPos; };
const RotorDef ROTOR_I   = {"EKMFLGDQVZNTOWYHXUSPAIBRCJ", 'Q', 'A'}; 
const RotorDef ROTOR_II  = {"AJDKSIRUXBLHWTMCQGZNPYFVOE", 'E', 'B'}; 
const RotorDef ROTOR_III = {"BDFHJLCPRTXVZNYEIWGAKMUSQO", 'V', 'C'}; 
const RotorDef ROTOR_IV  = {"ESOVPZJAYQUIRHXLNFTGKDCMWB", 'J', 'D'}; 
const RotorDef ROTOR_V   = {"VZBRGITYUPSDNHLXAWMJQOFEKC", 'Z', 'E'}; 
const char* REFLECTOR_B  = "YRUHQSLDPXNGOKMIEBFZCWVJAT";

class EnigmaRotor {
  public:
    int wiring[26], inverseWiring[26], notchIndex, position=0;
    void configure(const RotorDef& def) {
      notchIndex = def.notch - 'A'; position = def.startPos - 'A'; 
      for (int i = 0; i < 26; i++) { wiring[i] = def.wiring[i] - 'A'; inverseWiring[wiring[i]] = i; }
    }
    bool isAtNotch() { return position == notchIndex; }
    void step() { position = (position + 1) % 26; }
    int forward(int c) { return (wiring[(c + position) % 26] - position + 26) % 26; }
    int backward(int c) { return (inverseWiring[(c + position) % 26] - position + 26) % 26; }
};

class EnigmaMachine {
  private:
    EnigmaRotor activeRotors[5]; int numRotors = 0; int reflector[26]; int plugboard[26]; 
  public:
    EnigmaMachine() { 
      for(int i=0; i<26; i++) reflector[i] = REFLECTOR_B[i] - 'A';
      for(int i=0; i<26; i++) plugboard[i] = i;
      addPlug('J', 'C'); addPlug('A', 'F'); addPlug('D', 'R'); addPlug('E', 'M'); addPlug('U', 'Z');
    }
    void addPlug(char a, char b) {
      int idxA = a - 'A'; int idxB = b - 'A'; plugboard[idxA] = idxB; plugboard[idxB] = idxA;
    }
    void setupFromIDString(String ids) {
      numRotors = ids.length(); if (numRotors > 5) numRotors = 5;
      for (int i = 0; i < numRotors; i++) {
        switch(ids[i]) {
          case '1': activeRotors[i].configure(ROTOR_I); break;
          case '2': activeRotors[i].configure(ROTOR_II); break;
          case '3': activeRotors[i].configure(ROTOR_III); break;
          case '4': activeRotors[i].configure(ROTOR_IV); break;
          case '5': activeRotors[i].configure(ROTOR_V); break;
          default:  activeRotors[i].configure(ROTOR_I);
        }
      }
    }
    char encryptChar(char input) {
      if (input >= 'A' && input <= 'Z') input += 32;
      if (input < 'a' || input > 'z') return input;
      int c = input - 'a'; c = plugboard[c]; 
      bool shouldStep[5] = {false}; shouldStep[numRotors - 1] = true;
      for (int i = numRotors - 1; i > 0; i--) if (activeRotors[i].isAtNotch() && shouldStep[i]) shouldStep[i-1] = true;
      for (int i = 0; i < numRotors; i++) if (shouldStep[i]) activeRotors[i].step();
      for (int i = numRotors - 1; i >= 0; i--) c = activeRotors[i].forward(c);
      c = reflector[c];
      for (int i = 0; i < numRotors; i++) c = activeRotors[i].backward(c);
      c = plugboard[c]; return c + 'A'; 
    }
};

EnigmaMachine enigma;

// ==========================================
// 3. SETUP Y LOOP
// ==========================================

void setup() {
  Serial.begin(115200);
  
  // Conexión WiFi
  WiFi.mode(WIFI_STA);
  client.setInsecure();
  WiFi.begin(ssid, password);
  
  Serial.print("\nConectando a WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n✅ WiFi Conectado.");
  Serial.println("==============================================");
  Serial.println("💻 MODO INPUT SERIAL ACTIVADO");
  Serial.println("Escribe en la barra de arriba: MENSAJE-123");
  Serial.println("El ESP32 lo cifrará y lo mandará al GRUPO.");
  Serial.println("==============================================");
}

void loop() {
  // ESCUCHAR EL MONITOR SERIE
  if (Serial.available() > 0) {
    // Leemos lo que escribes hasta que presionas Enter
    String input = Serial.readStringUntil('\n');
    input.trim(); // Quitar espacios o saltos de línea basura

    if (input.length() > 0) {
      Serial.print("📥 Recibido: "); Serial.println(input);

      int guion = input.lastIndexOf('-');
      
      if (guion != -1) {
        String mensaje = input.substring(0, guion);
        String rotores = input.substring(guion + 1);
        rotores.trim();

        if (rotores.length() >= 3 && rotores.length() <= 5) {
          // 1. Configurar Enigma
          enigma.setupFromIDString(rotores);
          
          // 2. Cifrar
          String resultado = "";
          for (int k = 0; k < mensaje.length(); k++) resultado += enigma.encryptChar(mensaje[k]);

          String msgFinal = resultado + "-" + rotores;

          Serial.print("⚙️ Cifrado: "); Serial.println(msgFinal);
          Serial.println("📤 Enviando a Telegram...");

          // 3. Enviar al Grupo
          bool enviado = bot.sendMessage(id_Grupo, msgFinal, "Markdown");

          if (enviado) {
             Serial.println("✅ ¡ENVIADO CON ÉXITO AL GRUPO!");
          } else {
             Serial.println("❌ Error al enviar. Revisa conexión o Token.");
          }

        } else {
          Serial.println("⚠️ Error: Configuración de rotores inválida (min 3 dígitos). Ej: HOLA-123");
        }
      } else {
        Serial.println("⚠️ Error de Formato. Falta el guion. Usa: MENSAJE-ROTORES");
      }
      Serial.println("--- Esperando siguiente mensaje ---");
    }
  }
}
