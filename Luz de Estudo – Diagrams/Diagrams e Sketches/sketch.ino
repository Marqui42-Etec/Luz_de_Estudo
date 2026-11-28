// Luz de Estudo 
// Vinícius Gabriel Marcelino Maciel, 1-DS-PI; 
// Matheus Alves de Souza Marqui 1-DS-PI; 
// Nicolas Vicente Sanchez 1-DS-PI
// ESP32 DevKitC V4 (WROOM). Wokwi usa a rede virtual abaixo.
// Em uma placa física, substitua as duas credenciais pela rede local.
#include <WiFi.h>
#include <WebServer.h>
const char* REDE = "Wokwi-GUEST";
const char* SENHA = "";
const int LDR = 34, AJUSTE = 35, BOTAO = 27, LUZ = 26, SOM = 14;
const int VERMELHO = 32, VERDE = 25, AZUL = 33;
const int SEG[] = {13, 16, 17, 18, 19, 22, 21}; // A até G
const uint8_t DIGITOS[] = {0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
enum Estado { PRONTO, ESTUDANDO, CONCLUIDO };
Estado estado = PRONTO;
WebServer servidor(80);
unsigned long inicio, duracao, ultimaLeitura, mudancaBotao, ultimoLog;
int leituraLuz, minutos = 1;
bool escuro = false, luzLigada = false, cru = HIGH, estavel = HIGH;

void lerEntradas() {
  leituraLuz = analogRead(LDR);
  // Dois limites evitam oscilações da luz perto do ponto de troca.
    if (leituraLuz <= 1800) escuro = true;   // pouca luz = escuro
    if (leituraLuz >= 2300) escuro = false;  // muita luz = claro
  minutos = 1 + (analogRead(AJUSTE) * 9L) / 4096;
}
void iniciar(unsigned long agora) {
  inicio = agora;
  duracao = minutos * 60000UL; // Fixa a duração mesmo se o seletor mudar.
  estado = ESTUDANDO;
  noTone(SOM);
}
void lerBotao(unsigned long agora) {
  bool valor = digitalRead(BOTAO);
  if (valor != cru) { cru = valor; mudancaBotao = agora; }
  if (valor == estavel || agora - mudancaBotao < 35) return;
  estavel = valor;
  if (estavel == LOW) {
    if (estado == ESTUDANDO) estado = PRONTO;
    else iniciar(agora);
  }
}
unsigned long segundos(unsigned long agora) {
  if (estado == PRONTO) return minutos * 60UL;
  unsigned long decorrido = agora - inicio;
  if (estado == CONCLUIDO || decorrido >= duracao) return 0;
  return (duracao - decorrido + 999) / 1000;
}
const char* nomeEstado() {
  if (estado == ESTUDANDO) return "Estudando";
  return estado == PRONTO ? "Pronto" : "Concluído";
}
void atualizarSaidas(unsigned long agora) {
  if (estado == ESTUDANDO && agora - inicio >= duracao) {
    estado = CONCLUIDO;
    tone(SOM, 1700, 350); // Apenas na transição para concluído.
  }
  luzLigada = estado == ESTUDANDO && escuro;
  digitalWrite(LUZ, luzLigada);
  digitalWrite(VERMELHO, estado == CONCLUIDO);
  digitalWrite(VERDE, estado == ESTUDANDO);
  digitalWrite(AZUL, estado == PRONTO);
  int digito = (segundos(agora) + 59) / 60;
  for (int i = 0; i < 7; i++) digitalWrite(SEG[i], bitRead(DIGITOS[digito], i));
}

// O próprio ESP32 entrega o HTML. A atualização do painel não reinicia o ciclo.
const char PAGINA[] PROGMEM = R"HTML(<!doctype html><html lang="pt-BR"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta http-equiv="refresh" content="2"><title>Luz de Estudo</title><style>*{box-sizing:border-box}body{background:#edf3ee;color:#102d29;font:20px Arial;margin:0;padding:30px}main{background:white;border-top:8px solid #197260;max-width:580px;margin:auto;padding:28px}h1{margin:4px 0 12px}h2{font-size:16px;color:#287361}dl{margin:8px 0}td{padding:10px 0;border-bottom:1px solid #cbd9d3}dd{font-weight:bold;margin:0}small{color:#415d52}</style><main><h2>MONITOR DA BANCADA</h2><h1>Luz de Estudo</h1><table style="width:100%;border-collapse:collapse"><tr><td>Sessão</td><td style="text-align:right;font-weight:bold">@ESTADO@</td></tr><tr><td>Tempo no visor web</td><td style="text-align:right;font-weight:bold">@TEMPO@</td></tr><tr><td>Luz de apoio</td><td style="text-align:right;font-weight:bold">@LUZ@</td></tr><tr><td>Leitura do LDR</td><td style="text-align:right;font-weight:bold">@ADC@ / 4095</td></tr></table><small>Atualização a cada 2 segundos.</small></main></html>)HTML";
void painel() {
  unsigned long s = segundos(millis());
  char tempo[12];
  snprintf(tempo, sizeof tempo, "%lu:%02lu", s / 60, s % 60);
  String html(PAGINA);
  html.replace("@ESTADO@", nomeEstado());
  html.replace("@TEMPO@", tempo);
  html.replace("@LUZ@", luzLigada ? "Acesa" : "Apagada");
  html.replace("@ADC@", String(leituraLuz));
  servidor.send(200, "text/html; charset=utf-8", html);
}
void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  pinMode(BOTAO, INPUT_PULLUP);
  for (int p : {LUZ, SOM, VERMELHO, VERDE, AZUL}) pinMode(p, OUTPUT);
  for (int p : SEG) pinMode(p, OUTPUT);
  lerEntradas();
  atualizarSaidas(millis());
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(REDE, SENHA);
  servidor.on("/", HTTP_GET, painel);
  servidor.begin();
}
void loop() {
  unsigned long agora = millis();
  if (agora - ultimaLeitura >= 100) { ultimaLeitura = agora; lerEntradas(); }
  lerBotao(agora);
  atualizarSaidas(agora);
  if (WiFi.status() == WL_CONNECTED) servidor.handleClient();
  if (agora - ultimoLog >= 2000) {
    ultimoLog = agora;
    Serial.printf("%s | %lu s | LDR %d | LED %d | IP %s\n", nomeEstado(),
      segundos(agora), leituraLuz, luzLigada, WiFi.localIP().toString().c_str());
  }
  delay(1);
}
