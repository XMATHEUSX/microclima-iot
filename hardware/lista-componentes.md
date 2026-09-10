# Lista de componentes

## MVP (quatro vasos)

| Qtd | Item | Observação |
|-----|------|------------|
| 1 | ESP32 DevKit (WROOM-32) | Wi-Fi integrado, ADC de 12 bits |
| 4 | Sensor capacitivo de umidade do solo v1.2 ou v2.0 | Evitar sensores resistivos (corroem) |
| 4 | Mini bomba submersa 3–5 V DC | Vazão típica 80–120 L/h |
| 1 | Módulo relé 4 canais 5 V (optoacoplado) ou 4× MOSFET (IRLZ44N) | MOSFET permite PWM se necessário |
| 1 | Sensor de nível tipo boia (reed switch) | Contato NA ou NF |
| 1 | Módulo RTC DS3231 | Com bateria CR2032 |
| 1 | Fonte 5 V 3 A | Bombas juntas podem passar de 1 A |
| 1 | Reservatório 5–10 L | Tampa para reduzir evaporação |
| 4 m | Mangueira de silicone 4 mm | Comprimento conforme distância dos vasos |
| 4 | Cabeça impressa em 3D para a borda do vaso | Mantém o sensor vertical e afasta a saída de água |
| — | Jumpers, protoboard ou placa perfurada, capacitores 100 nF e 100 µF | Desacoplamento na alimentação das bombas |
| 4 | Diodo 1N4007 | Flyback em paralelo com cada bomba (se usar MOSFET) |

## Evoluções futuras (fora do MVP)

| Item | Uso |
|------|-----|
| Sensor BH1750 | Luminosidade |
| Servo ou motor de passo | Cortina automatizada |
| Painel solar + bateria 18650 + carregador TP4056 | Autonomia energética |
| Válvula solenoide + sensor de nível analógico | Reposição automática de água |
