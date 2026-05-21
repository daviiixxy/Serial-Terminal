/*
 * led_serial.ino - Controle de LED via Porta Serial
 *
 * Comandos aceitos (enviar pelo Terminal Serial):
 *   "ON"   -> Liga o LED
 *   "OFF"  -> Desliga o LED
 *
 * Compativel com Arduino Uno, Nano, ESP32, etc.
 * Baud Rate: 115200
 */

#define LED_PIN 13  /* Pino 13: LED embutido do Arduino Mega */

void setup()
{
    Serial.begin(115200);
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);

    Serial.println("[MCU] LED Serial Control - Pronto!");
    Serial.println("[MCU] Comandos: ON / OFF");
}

void loop()
{
    if (Serial.available()) {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();

        if (cmd.equalsIgnoreCase("ON")) {
            digitalWrite(LED_PIN, HIGH);
            Serial.println("[MCU] LED: LIGADO");
        }
        else if (cmd.equalsIgnoreCase("OFF")) {
            digitalWrite(LED_PIN, LOW);
            Serial.println("[MCU] LED: DESLIGADO");
        }
        else {
            Serial.print("[MCU] Comando desconhecido: ");
            Serial.println(cmd);
        }
    }
}
