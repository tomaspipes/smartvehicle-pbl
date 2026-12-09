
/*
 * ============================================================
 * PROJETO: SmartVehicle - Veiculo Conectado
 * FIRMWARE: v0.7 - Velocidade Estimada
 * ============================================================
 *
 * OBJETIVO:
 * Controlar os dois motores DC de um veiculo atraves do ESP32,
 * utilizando o controlador TB6612FNG.
 *
 * O sensor ultrassonico HC-SR04 permite detetar obstaculos
 * e bloquear movimentos que envolvam avanco.
 *
 * FUNCIONALIDADES IMPLEMENTADAS:
 * - Avancar
 * - Recuar
 * - Virar a esquerda
 * - Virar a direita
 * - Parar
 * - Paragem automatica apos 300 milissegundos
 * - Bloqueio do avanco perante obstaculos
 * - Bloqueio do avanco em caso de medicao invalida
 *
 * COMANDOS PELO MONITOR SERIE:
 * F = Frente
 * R = Recuar
 * E = Esquerda
 * D = Direita
 * P = Parar
 *
 * HARDWARE:
 * - ESP32: microcontrolador principal
 * - TB6612FNG: controlador dos motores
 * - Motor A: roda direita
 * - Motor B: roda esquerda
 * - HC-SR04: sensor ultrassonico frontal
 *
 * ALIMENTACAO:
 * - ESP32: USB do computador, durante os testes
 * - TB6612FNG VCC: 3,3 V do ESP32
 * - TB6612FNG VM: quatro pilhas AA
 * - GND comum entre ESP32, controlador e pilhas
 *
 * ATENCAO:
 * O pino ECHO do HC-SR04 utiliza um divisor de tensao
 * externo para proteger a entrada de 3,3 V do ESP32.
 *
 * O limite de 300 ms e uma medida provisoria de teste.
 * O controlo continuo e a comunicacao com o servidor
 * ainda nao estao implementados.
 *
 * ============================================================
 */

// ============================================================
// CONFIGURACAO DA REDE WI-FI
// ============================================================

// Bibliotecas

#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

// Nome da rede Wi-Fi de 2,4 GHz
const char* ssid = "CONFIGURAR_SSID";

// Palavra-passe da rede Wi-Fi
const char* password = "CONFIGURAR_PASSWORD";


// ============================================================
// SERVIDOR HTTP - API REST
// ============================================================

// Cria o servidor HTTP na porta 80.
// Permitira receber comandos e consultar o estado do veiculo.

WebServer servidor(80);

// ============================================================
// 1. DEFINICAO DOS PINOS DOS MOTORES
// ============================================================

// MOTOR A - RODA DIREITA
//
// AIN1 e AIN2 definem o sentido de rotacao.
// PWMA controla a ativacao e a potencia aplicada ao motor.
//
// Estes numeros correspondem aos GPIO do ESP32.

const int AIN1 = 25;
const int AIN2 = 26;
const int PWMA = 27;


// MOTOR B - RODA ESQUERDA
//
// O funcionamento e equivalente ao Motor A,
// mas utiliza o segundo canal do TB6612FNG.
//
// Os sentidos logicos sao diferentes dos do Motor A
// porque os motores estao montados em lados opostos.

const int BIN1 = 32;
const int BIN2 = 33;
const int PWMB = 14;


// ============================================================
// 2. DEFINICAO DOS PINOS DO SENSOR HC-SR04
// ============================================================

// TRIG (Trigger):
// O ESP32 envia um impulso eletrico de 10 microssegundos
// para iniciar uma medicao ultrassonica.
//
// ECHO:
// O sensor devolve um impulso cuja duracao depende
// da distancia ao obstaculo.
//
// IMPORTANTE:
// O sinal ECHO passa por um divisor de tensao externo
// antes de chegar ao GPIO 19.

const int TRIG = 21;
const int ECHO = 19;


// ============================================================
// SENSOR DE VELOCIDADE LM393 - RODA
// ============================================================

const int PIN_ENCODER = 34;

// Contador de impulsos detetados pelo sensor
volatile uint32_t pulsosEncoder = 0;

// Funcao executada quando chega um impulso
void IRAM_ATTR contarPulsoEncoder() {
  pulsosEncoder++;
}


// ============================================================
// 3. CONFIGURACAO DA POTENCIA DOS MOTORES
// ============================================================

// A velocidade e controlada utilizando PWM.
//
// PWM = Pulse Width Modulation (modulacao por largura
// de impulso).
//
// Em vez de fornecer continuamente energia ao motor,
// o controlador alterna rapidamente entre ligado
// e desligado.
//
// Um valor superior aumenta o tempo em que o sinal
// permanece ativo, aumentando a potencia media.
//
// No analogWrite utilizado neste firmware:
// 0   = sinal sempre desligado
// 255 = sinal sempre ativo
//
// 110 representa aproximadamente 43% do ciclo ativo.
// Isto NAO significa necessariamente 43% da velocidade.
//
// Escolhemos 110 para realizar testes com potencia
// reduzida, em vez de utilizar a potencia maxima.

const int VELOCIDADE = 110;


// ============================================================
// DIMENSOES DA RODA - CALCULO DE VELOCIDADE
// ============================================================

const float DIAMETRO_RODA_M = 0.06f;

// Distancia percorrida numa volta completa da roda
const float CIRCUNFERENCIA_RODA_M = PI * DIAMETRO_RODA_M;


// RPM aproximadas, medidas com as rodas suspensas
// e com PWM = 110
const float RPM_RODA_REFERENCIA = 120.0f;

// Velocidade linear estimada em km/h
const float VELOCIDADE_REFERENCIA_KMH =
  CIRCUNFERENCIA_RODA_M * RPM_RODA_REFERENCIA * 0.06f;


// ============================================================
// 4. CONFIGURACAO DOS TEMPOS
// ============================================================

// DURACAO_MOVIMENTO:
//
// Cada comando de movimento dura no maximo 300 ms.
//
// 1000 ms = 1 segundo
// 300 ms  = 0,3 segundos
//
// Esta limitacao evita que o motor fique continuamente
// ligado durante os testes.
//
// Numa versao futura, o movimento devera ser controlado
// pelo sistema hold-to-move e por um timeout de seguranca.

const unsigned long DURACAO_MOVIMENTO = 300;


// INTERVALO_MEDICAO:
//
// Intervalo minimo entre novas leituras do HC-SR04.
//
// O sensor e consultado aproximadamente a cada 100 ms,
// embora o tempo efetivo dependa da execucao do programa.
//
// unsigned long e utilizado para armazenar tempos
// em milissegundos, sem valores negativos.

const unsigned long INTERVALO_MEDICAO = 100;


// ============================================================
// 5. LIMITES DE SEGURANCA DO SENSOR
// ============================================================

// DISTANCIA_BLOQUEIO:
//
// Se o sensor identificar um obstaculo a 20 cm ou menos,
// os movimentos para a frente sao bloqueados.

const float DISTANCIA_BLOQUEIO = 20.0;


// DISTANCIA_LIBERTACAO:
//
// O avanco so volta a ser permitido quando
// a distancia atingir pelo menos 25 cm.
//
// Porque utilizamos dois valores diferentes?
//
// Para evitar que o sistema alterne rapidamente
// entre permitir e bloquear o movimento quando
// um objeto esta proximo dos 20 cm.
//
// Esta tecnica chama-se HISTERESE.
//
// Exemplo:
// 18 cm -> bloqueado
// 22 cm -> continua bloqueado
// 26 cm -> permitido
// 23 cm -> continua permitido
// 19 cm -> bloqueado novamente

const float DISTANCIA_LIBERTACAO = 25.0;


// ============================================================
// 6. VARIAVEIS DE ESTADO
// ============================================================

// bool representa um valor logico:
// true  = verdadeiro
// false = falso


// Indica se algum movimento esta atualmente ativo.
//
// E utilizado para controlar a paragem automatica.

bool movimentoAtivo = false;


// Indica se o movimento atual envolve avanco.
//
// Isto inclui:
// - Avancar em linha reta
// - Virar a esquerda
// - Virar a direita
//
// Na marcha-atras, este valor permanece false.
//
// Permite impedir movimentos na direcao de um
// obstaculo frontal.

bool movimentoParaFrente = false;


// Indica se o avanco esta bloqueado.
//
// Comeca em true por seguranca.
//
// Quando o ESP32 arranca, ainda nao sabe
// se existe um obstaculo.
//
// Por isso, nao permite avancar ate receber
// uma medicao valida e segura do HC-SR04.

bool bloqueioFrontal = true;

// ==========================================================
// DISTANCIA MEDIDA PELO SENSOR HC-SR04
// ==========================================================

// Guarda a ultima distancia valida, em centimetros.
// -1 indica que ainda nao existe uma medicao valida.

float distanciaFrontalCm = -1.0;


// Regista o instante em que o movimento comecou.
//
// millis() devolve o tempo decorrido, em milissegundos,
// desde o arranque do ESP32.

unsigned long inicioMovimento = 0;


// Regista o instante da ultima medicao de distancia.
//
// Permite respeitar o intervalo entre leituras
// sem utilizar delay() para controlar esse intervalo.

unsigned long ultimaMedicao = 0;


// ============================================================
// 7. FUNCAO DE CONTROLO DO MOTOR A - DIREITO
// ============================================================

// Esta funcao recebe um valor chamado "direcao".
//
// direcao =  1 -> avanca
// direcao = -1 -> recua
// direcao =  0 -> para
//
// void significa que a funcao nao devolve um valor.
//
// O TB6612FNG utiliza AIN1 e AIN2 para decidir
// o sentido da corrente aplicada ao Motor A.

void moverMotorA(int direcao) {

  // Desativa temporariamente o PWM antes de alterar
  // os sinais que definem o sentido de rotacao.
  //
  // Isto evita manter o motor acionado enquanto
  // alteramos AIN1 e AIN2.

  analogWrite(PWMA, 0);


  // Operador ternario:
  //
  // condicao ? valor_se_verdadeiro : valor_se_falso
  //
  // Exemplo:
  // direcao == -1 ? HIGH : LOW
  //
  // Se direcao for -1, escreve HIGH.
  // Caso contrario, escreve LOW.
  //
  // HIGH corresponde ao nivel logico alto.
  // LOW corresponde ao nivel logico baixo.

  digitalWrite(AIN1, direcao == -1 ? HIGH : LOW);
  digitalWrite(AIN2, direcao == 1 ? HIGH : LOW);


  // Se o valor recebido for diferente de zero,
  // ativa o PWM e permite que o motor rode.
  //
  // Se direcao for zero, o motor permanece parado
  // porque o PWM continua a zero.

  if (direcao != 0) {
    analogWrite(PWMA, VELOCIDADE);
  }
}


// ============================================================
// 8. FUNCAO DE CONTROLO DO MOTOR B - ESQUERDO
// ============================================================

// Utiliza a mesma logica do Motor A.
//
// No entanto, os estados HIGH e LOW sao invertidos
// em relacao ao Motor A.
//
// Isto foi definido depois dos testes fisicos,
// porque os motores estao montados em lados opostos.
//
// Assim, direcao = 1 corresponde a avanco nos dois
// motores, apesar de os sinais eletricos serem diferentes.

void moverMotorB(int direcao) {

  // Desativar o PWM antes de mudar de sentido.

  analogWrite(PWMB, 0);


  // Definir o sentido de rotacao do Motor B.

  digitalWrite(BIN1, direcao == 1 ? HIGH : LOW);
  digitalWrite(BIN2, direcao == -1 ? HIGH : LOW);


  // Ativar o motor se a direcao for diferente de zero.

  if (direcao != 0) {
    analogWrite(PWMB, VELOCIDADE);
  }
}


// ============================================================
// 9. FUNCAO DE PARAGEM DOS DOIS MOTORES
// ============================================================

// Centralizamos a paragem numa unica funcao.
//
// Vantagens:
// - Evita repetir codigo.
// - Permite parar ambos os motores com uma chamada.
// - Facilita a implementacao de mecanismos de seguranca.

void pararMotores() {

  // Enviar direcao zero a ambos os motores.
  //
  // O PWM fica a zero e os sinais de direcao
  // passam para LOW.

  moverMotorA(0);
  moverMotorB(0);


  // Atualizar o estado interno do programa.
  //
  // O ESP32 passa a considerar que nao existe
  // movimento ativo nem movimento frontal.

  movimentoAtivo = false;
  movimentoParaFrente = false;
}


// ============================================================
// 10. FUNCAO PARA EXECUTAR UM MOVIMENTO
// ============================================================

// Esta funcao recebe duas direcoes:
//
// direcaoA -> Motor A (direito)
// direcaoB -> Motor B (esquerdo)
//
// Permite combinar os movimentos dos motores.
//
// Exemplos:
//
// executarMovimento(1, 1)   -> Frente
// executarMovimento(-1,-1)  -> Recuar
// executarMovimento(1, 0)   -> Esquerda
// executarMovimento(0, 1)   -> Direita
//
// O SmartVehicle utiliza tracao diferencial:
// a direcao do veiculo depende da combinacao
// das velocidades das rodas esquerda e direita.

void executarMovimento(int direcaoA, int direcaoB) {

  // Garantir que o movimento anterior e interrompido
  // antes de iniciar um movimento novo.

  pararMotores();


  // Aplicar as direcoes aos dois motores.

  moverMotorA(direcaoA);
  moverMotorB(direcaoB);


  // Guardar o instante em que o movimento comecou.
  //
  // Sera utilizado para parar automaticamente
  // ao fim de 300 ms.

  inicioMovimento = millis();


  // Assinalar que existe movimento ativo.

  movimentoAtivo = true;


  // Verificar se alguma roda esta a avancar.
  //
  // || significa OU logico.
  //
  // Se pelo menos um dos motores tiver direcao 1,
  // consideramos que existe movimento frontal.
  //
  // Isto permite aplicar a seguranca tanto ao
  // avanco em linha reta como as viragens.

  movimentoParaFrente = (direcaoA == 1 || direcaoB == 1);
}


// ============================================================
// VELOCIDADE ESTIMADA DO SMARTVEHICLE
// ============================================================

float obterVelocidadeEstimadaKmh() {

  // Sem movimento, a velocidade estimada e zero.
  if (!movimentoAtivo) {
    return 0.0f;
  }

  // Respeitar o timeout de seguranca dos motores.
  if (millis() - inicioMovimento >= DURACAO_MOVIMENTO) {
    return 0.0f;
  }

  // Estimativa experimental com PWM = 110.
  return VELOCIDADE_REFERENCIA_KMH;
}

// ============================================================
// 11. FUNCAO DE MEDICAO E SEGURANCA DO HC-SR04
// ============================================================

// Esta funcao:
// 1. Verifica se chegou o momento de medir.
// 2. Envia o impulso TRIG.
// 3. Recebe o impulso ECHO.
// 4. Calcula a distancia.
// 5. Atualiza o estado de bloqueio.
// 6. Interrompe movimentos frontais perigosos.
//
// A seguranca funciona localmente no ESP32.
// Nao depende de um servidor ou dashboard.

void atualizarSensor() {

  // Obter o tempo atual desde o arranque.

  unsigned long agora = millis();


  // Verificar se ja decorreram 100 ms
  // desde a ultima medicao.
  //
  // Se ainda nao passaram 100 ms, return termina
  // esta chamada da funcao, sem fazer nova medicao.
  //
  // Isto evita medir continuamente sem intervalo.

  if (agora - ultimaMedicao < INTERVALO_MEDICAO) {
    return;
  }


  // Atualizar o instante da ultima medicao.

  ultimaMedicao = agora;

  // Reiniciar o valor antes de cada nova medicao.
  // -1 significa que a leitura nao e valida.

  distanciaFrontalCm = -1.0;


  // ----------------------------------------------------------
  // 11.1. Enviar impulso de medicao ao HC-SR04
  // ----------------------------------------------------------

  // Garantir que TRIG comeca em LOW.

  digitalWrite(TRIG, LOW);


  // Esperar 2 microssegundos para estabilizar o sinal.
  //
  // 1 microssegundo = 0,000001 segundos.

  delayMicroseconds(2);


  // Colocar TRIG em HIGH durante 10 microssegundos.
  //
  // Este impulso faz o HC-SR04 iniciar a medicao.

  digitalWrite(TRIG, HIGH);
  delayMicroseconds(10);


  // Terminar o impulso de TRIG.

  digitalWrite(TRIG, LOW);


  // ----------------------------------------------------------
  // 11.2. Receber o sinal ECHO
  // ----------------------------------------------------------

  // pulseIn() mede quanto tempo o pino ECHO
  // permanece no estado HIGH.
  //
  // O resultado e devolvido em microssegundos.
  //
  // O numero 30000 e o tempo maximo de espera
  // de aproximadamente 30 milissegundos.
  //
  // Se nao for detetado um impulso valido
  // dentro do limite, pulseIn() devolve zero.
  //
  // IMPORTANTE:
  // pulseIn() bloqueia temporariamente a execucao
  // enquanto aguarda pelo sinal ou pelo timeout.

  unsigned long duracao = pulseIn(ECHO, HIGH, 30000);


  // Guardar o estado anterior do bloqueio.
  //
  // Mais abaixo, utilizaremos este valor
  // para descobrir se o estado mudou.

  bool bloqueioAnterior = bloqueioFrontal;


  // ----------------------------------------------------------
  // 11.3. Tratar ausencia de resposta
  // ----------------------------------------------------------

  // Se o sensor nao devolver um impulso valido,
  // bloqueamos o avanco.
  //
  // E uma abordagem de seguranca:
  // na ausencia de informacao fiavel,
  // nao devemos assumir que o caminho esta livre.

  if (duracao == 0) {

    bloqueioFrontal = true;
  } else {

    // --------------------------------------------------------
    // 11.4. Calcular a distancia
    // --------------------------------------------------------

    // O tempo recebido corresponde ao percurso completo
    // do som: desde o sensor ate ao objeto e de volta.
    //
    // A conversao aproximada para centimetros e:
    //
    // distancia_cm = duracao_microssegundos / 58
    //
    // O fator 58 ja considera a velocidade aproximada
    // do som e a viagem de ida e volta.

    float distancia = duracao / 58.0;

    // Guardar apenas distancias dentro do intervalo valido.
    if (distancia >= 2.0 && distancia <= 400.0) {
      distanciaFrontalCm = distancia;
    }


    // --------------------------------------------------------
    // 11.5. Validar o intervalo da medicao
    // --------------------------------------------------------

    // O HC-SR04 possui um intervalo tipico
    // de medicao de aproximadamente 2 a 400 cm.
    //
    // Leituras fora deste intervalo sao rejeitadas
    // por nao serem consideradas fiaveis.

    if (distancia < 2.0 || distancia > 400.0) {

      bloqueioFrontal = true;
    }


    // --------------------------------------------------------
    // 11.6. Bloquear quando o objeto esta demasiado perto
    // --------------------------------------------------------

    // Se a distancia for igual ou inferior a 20 cm,
    // bloquear os movimentos frontais.

    else if (distancia <= DISTANCIA_BLOQUEIO) {

      bloqueioFrontal = true;
    }


    // --------------------------------------------------------
    // 11.7. Libertar quando existe distancia suficiente
    // --------------------------------------------------------

    // Se a distancia for igual ou superior a 25 cm,
    // permitir novamente os movimentos frontais.
    //
    // Entre 20 e 25 cm, nenhuma destas condicoes
    // altera o estado anterior.
    //
    // Este comportamento implementa a histerese.

    else if (distancia >= DISTANCIA_LIBERTACAO) {

      bloqueioFrontal = false;
    }
  }


  // ----------------------------------------------------------
  // 11.8. Interromper movimento frontal perigoso
  // ----------------------------------------------------------

  // && significa E logico.
  //
  // Esta condicao so e verdadeira quando:
  //
  // 1. O avanco esta bloqueado.
  // 2. Existe um movimento frontal ativo.
  //
  // Se ambas as condicoes forem verdadeiras,
  // os motores sao imediatamente comandados a parar.
  //
  // A resposta nao e instantanea em termos fisicos:
  // depende do intervalo de medicao, do pulseIn()
  // e do tempo de resposta dos motores.

  if (bloqueioFrontal && movimentoParaFrente) {

    pararMotores();

    Serial.println("SEGURANCA: MOVIMENTO INTERROMPIDO");
  }


  // ----------------------------------------------------------
  // 11.9. Comunicar alteracoes do estado de seguranca
  // ----------------------------------------------------------

  // != significa DIFERENTE DE.
  //
  // Apenas escrevemos uma mensagem quando o estado
  // de bloqueio muda.
  //
  // Isto evita imprimir a mesma mensagem
  // continuamente no Monitor Serie.

  if (bloqueioFrontal != bloqueioAnterior) {

    if (bloqueioFrontal) {

      Serial.println("SEGURANCA: AVANCO BLOQUEADO");
    } else {

      Serial.println("SEGURANCA: AVANCO PERMITIDO");
    }
  }
}


// ============================================================
// 12. SETUP - INICIALIZACAO DO ESP32
// ============================================================

// setup() e executada uma unica vez,
// quando o ESP32 arranca ou e reiniciado.
//
// Serve para configurar os pinos e preparar
// os componentes para a execucao do programa.

void setup() {

  // Iniciar a comunicacao serie a 115200 baud.
  //
  // Permite receber comandos do computador e
  // apresentar mensagens no Monitor Serie.

  Serial.begin(115200);


  // ----------------------------------------------------------
  // 12.1. Configurar pinos do Motor A
  // ----------------------------------------------------------

  // OUTPUT significa que o ESP32 vai enviar sinais
  // eletricos atraves destes pinos.

  pinMode(AIN1, OUTPUT);
  pinMode(AIN2, OUTPUT);
  pinMode(PWMA, OUTPUT);


  // ----------------------------------------------------------
  // 12.2. Configurar pinos do Motor B
  // ----------------------------------------------------------

  pinMode(BIN1, OUTPUT);
  pinMode(BIN2, OUTPUT);
  pinMode(PWMB, OUTPUT);


  // ----------------------------------------------------------
  // 12.3. Configurar pinos do HC-SR04
  // ----------------------------------------------------------

  // TRIG e uma saida porque envia o impulso
  // de inicio da medicao.
  //
  // ECHO e uma entrada porque recebe
  // o impulso de resposta do sensor.

  pinMode(TRIG, OUTPUT);
  pinMode(ECHO, INPUT);


  // Configurar o sensor de velocidade LM393
  pinMode(PIN_ENCODER, INPUT);

  // Contar impulsos quando o sinal passa de HIGH para LOW
  attachInterrupt(
    digitalPinToInterrupt(PIN_ENCODER),
    contarPulsoEncoder,
    FALLING);

  // ----------------------------------------------------------
  // 12.4. Definir estado inicial seguro
  // ----------------------------------------------------------

  // Garantir que TRIG nao fica permanentemente ativo.

  digitalWrite(TRIG, LOW);


  // Garantir que o programa comeca com
  // ambos os motores parados.

  pararMotores();


  // ----------------------------------------------------------
  // 12.5. Apresentar informacao ao utilizador
  // ----------------------------------------------------------

  // As mensagens seguintes aparecem no Monitor Serie
  // e indicam a versao e os comandos disponiveis.

  Serial.println("SmartVehicle v0.4");
  Serial.println("F = Frente");
  Serial.println("R = Recuar");
  Serial.println("E = Esquerda");
  Serial.println("D = Direita");
  Serial.println("P = Parar");
  Serial.println("Seguranca HC-SR04 ativa");

  // Iniciar a ligacao Wi-Fi depois de configurar
  // os motores e o sensor HC-SR04.
  iniciarWiFi();

  // Registar o endpoint que devolve o estado do veiculo.
  servidor.on("/api/status", HTTP_GET, responderEstado);

  // Receber comandos HTTP enviados pelo dashboard.
  servidor.on("/api/control", HTTP_POST, receberControlo);

  // Iniciar o servidor HTTP na porta 80.
  servidor.begin();

  Serial.println("Servidor HTTP iniciado!");
}

// ============================================================
// API REST - CONSULTAR ESTADO DO VEICULO
// ============================================================

void responderEstado() {

  // ==========================================================
  // ESTADO REAL DO SMARTVEHICLE
  // Endpoint: GET /api/status
  // ==========================================================

  String resposta = "{";

  // Estado do bloqueio frontal.
  resposta += "\"bloqueioFrontal\":";
  resposta += (bloqueioFrontal ? "true" : "false");

  // Estado dos motores.
  resposta += ",\"movimentoAtivo\":";
  resposta += (movimentoAtivo ? "true" : "false");

  // Distancia real medida pelo HC-SR04.
  resposta += ",\"distanciaFrontalCm\":";

  if (distanciaFrontalCm >= 2.0 && distanciaFrontalCm <= 400.0) {

    // Enviar distancia com uma casa decimal.
    resposta += String(distanciaFrontalCm, 1);

  } else {

    // JSON null indica medicao indisponivel.
    resposta += "null";
  }


  // ============================================================
  // VELOCIDADE ESTIMADA EM KM/H
  // ============================================================

  resposta += ",\"velocidadeEstimadaKmh\":";
  resposta += String(obterVelocidadeEstimadaKmh(), 2);

  resposta += "}";

  // Enviar resposta HTTP em formato JSON.
  servidor.send(200, "application/json", resposta);
}

char interpretarMovimento(float throttle, float steering) {

  // Ainda nao suportamos viragens em marcha-atras.
  // X indica uma combinacao nao suportada.
  if (throttle < 0 && steering != 0) {
    return 'X';
  }

  // Recuar
  if (throttle < 0) {
    return 'R';
  }

  // Virar a esquerda
  if (steering < 0) {
    return 'E';
  }

  // Virar a direita
  if (steering > 0) {
    return 'D';
  }

  // Avancar
  if (throttle > 0) {
    return 'F';
  }

  // Sem movimento solicitado
  return 'P';
}


bool executarComandoSeguro(char comando) {

  // Atualizar a leitura do sensor antes de decidir.
  atualizarSensor();

  // Paragem solicitada pelo utilizador.
  if (comando == 'P') {
    pararMotores();
    return true;
  }

  // Comandos desconhecidos ou nao suportados.
  if (comando != 'F' && comando != 'R' && comando != 'E' && comando != 'D') {

    pararMotores();
    return false;
  }

  // Avanco e viragens utilizam pelo menos
  // uma roda em movimento para a frente.
  // Por isso, dependem do sensor HC-SR04.
  if ((comando == 'F' || comando == 'E' || comando == 'D') && bloqueioFrontal) {

    pararMotores();

    Serial.println("MOVIMENTO BLOQUEADO: OBSTACULO OU SENSOR");
    return false;
  }

  // Executar o movimento permitido.
  switch (comando) {

    case 'F':
      executarMovimento(1, 1);
      break;

    case 'R':
      executarMovimento(-1, -1);
      break;

    case 'E':
      executarMovimento(1, 0);
      break;

    case 'D':
      executarMovimento(0, 1);
      break;
  }

  return true;
}

// ============================================================
// API REST - RECEBER COMANDOS DO DASHBOARD
// ============================================================


void receberControlo() {

  // ==========================================================
  // 1. RECEBER O PEDIDO HTTP
  // ==========================================================

  String corpo = servidor.arg("plain");

  // Rejeitar pedidos vazios ou demasiado grandes.
  if (corpo.length() == 0 || corpo.length() > 128) {
    servidor.send(400, "application/json",
                  "{\"erro\":\"pedido_invalido\"}");
    return;
  }

  // ==========================================================
  // 2. INTERPRETAR O JSON
  // ==========================================================

  JsonDocument documento;

  DeserializationError erro = deserializeJson(documento, corpo);

  // Rejeitar JSON incorreto.
  if (erro || !documento.is<JsonObject>()) {
    servidor.send(400, "application/json",
                  "{\"erro\":\"json_invalido\"}");
    return;
  }

  // ==========================================================
  // 3. VALIDAR OS CAMPOS
  // ==========================================================

  JsonVariant throttleJson = documento["throttle"];
  JsonVariant steeringJson = documento["steering"];

  // Os dois campos devem conter valores numericos.
  bool throttleValido =
    throttleJson.is<int>() || throttleJson.is<double>();

  bool steeringValido =
    steeringJson.is<int>() || steeringJson.is<double>();

  if (!throttleValido || !steeringValido) {
    servidor.send(400, "application/json",
                  "{\"erro\":\"campos_invalidos\"}");
    return;
  }

  float throttle = throttleJson.as<float>();
  float steering = steeringJson.as<float>();

  // Aceitar apenas valores entre -1 e 1.
  if (!(throttle >= -1.0f && throttle <= 1.0f) || !(steering >= -1.0f && steering <= 1.0f)) {

    servidor.send(400, "application/json",
                  "{\"erro\":\"valores_invalidos\"}");
    return;
  }

  // ==========================================================
  // 4. APRESENTAR OS COMANDOS VALIDADOS
  // ==========================================================

  Serial.println("Comando HTTP validado:");

  Serial.print("Throttle: ");
  Serial.println(throttle);

  Serial.print("Steering: ");
  Serial.println(steering);

  // ==========================================================
  // INTERPRETAR O MOVIMENTO SOLICITADO
  // ==========================================================

  // Converter throttle e steering num comando do firmware.
  char comando = interpretarMovimento(throttle, steering);

  // Apresentar o resultado no Monitor Serie.
  // F = Frente, R = Recuar, E = Esquerda,
  // D = Direita, P = Parar, X = Nao suportado.

  Serial.print("Movimento interpretado: ");
  Serial.println(comando);


  // ==========================================================
  // 5. EXECUTAR O COMANDO COM AS VERIFICACOES DE SEGURANCA
  // ==========================================================

  // A funcao verifica o bloqueio frontal antes de
  // permitir movimentos que avancem o veiculo.
  bool executado = executarComandoSeguro(comando);

  // Registar o resultado no Monitor Serie.
  Serial.print("Comando executado: ");
  Serial.println(executado ? "SIM" : "NAO");

  // Informar o dashboard se o comando foi executado.
  servidor.send(
    200,
    "application/json",
    executado
      ? "{\"recebido\":true,\"executado\":true}"
      : "{\"recebido\":true,\"executado\":false}");
}

// ============================================================
// 13. LOOP - EXECUCAO CONTINUA
// ============================================================

// Ao contrario de setup(), loop() e executada
// continuamente enquanto o ESP32 estiver ligado.
//
// E aqui que o sistema:
// - Consulta o sensor.
// - Verifica se deve parar os motores.
// - Recebe comandos.
// - Executa os movimentos solicitados.



// ============================================================
// LIGACAO A REDE WI-FI
// ============================================================

void iniciarWiFi() {

  Serial.println("A ligar ao Wi-Fi...");

  // Configurar o ESP32 como cliente da rede.
  WiFi.mode(WIFI_STA);

  // Iniciar a ligacao.
  WiFi.begin(ssid, password);

  // Limitar a tentativa de ligacao a 20 segundos.
  unsigned long inicio = millis();

  while (WiFi.status() != WL_CONNECTED && millis() - inicio < 20000) {

    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.println("Wi-Fi ligado!");

    Serial.print("Endereco IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println();
    Serial.println("Falha na ligacao Wi-Fi.");
  }
}

void loop() {


  // ----------------------------------------------------------
  // 13.1. Atualizar o sensor de distancia
  // ----------------------------------------------------------

  // Verificar o HC-SR04 e atualizar o bloqueio frontal.
  //
  // Esta operacao ocorre independentemente
  // de o utilizador estar a enviar comandos.

  atualizarSensor();


  // ----------------------------------------------------------
  // 13.2. Paragem automatica por tempo
  // ----------------------------------------------------------

  // Verificar se existe movimento ativo
  // E se ja passaram 300 ms desde o inicio.
  //
  // millis() - inicioMovimento calcula
  // o tempo decorrido.
  //
  // Ao contrario de delay(300), esta abordagem
  // nao obriga o programa a ficar parado durante
  // os 300 ms.
  //
  // Assim, o loop pode continuar a consultar
  // o sensor e a receber comandos.
  //
  // Nota: pulseIn() ainda pode introduzir um atraso
  // de ate aproximadamente 30 ms.

  if (movimentoAtivo && millis() - inicioMovimento >= DURACAO_MOVIMENTO) {

    pararMotores();

    Serial.println("PARAGEM AUTOMATICA");
  }

  // ============================================================
  // PROCESSAR PEDIDOS HTTP
  // ============================================================

  // Verificar se chegaram pedidos atraves da rede Wi-Fi.
  // O servidor encaminha cada pedido para a funcao
  // correspondente ao endpoint solicitado.
  //
  // Neste momento, apenas GET /api/status esta registado.
  // O controlo dos motores continua independente da API.

  servidor.handleClient();


  // ============================================================
  // TESTE DO ENCODER LM393
  // ============================================================

  static unsigned long ultimaLeituraEncoder = 0;

  // Apresentar os impulsos a cada segundo
  if (millis() - ultimaLeituraEncoder >= 1000) {
    ultimaLeituraEncoder = millis();

    Serial.print("Impulsos do encoder: ");
    Serial.println(pulsosEncoder);
  }



  // ----------------------------------------------------------
  // 13.3. Verificar se chegou um comando
  // ----------------------------------------------------------

  // Serial.available() devolve a quantidade
  // de caracteres recebidos e ainda nao lidos.
  //
  // Se for superior a zero, existe informacao
  // disponivel para processar.

  if (Serial.available() > 0) {

    // Ler um caracter recebido.
    //
    // Exemplo: se escrevermos F no Monitor Serie,
    // comando passa a conter 'F'.

    char comando = Serial.read();


    // --------------------------------------------------------
    // 13.4. Ignorar caracteres sem significado
    // --------------------------------------------------------

    // O Monitor Serie pode enviar caracteres adicionais
    // ao pressionar Enter.
    //
    // '\n' representa uma mudanca de linha.
    // '\r' representa um retorno de carro.
    // ' ' representa um espaco.
    //
    // Nenhum destes caracteres corresponde
    // a um comando de movimento.
    //
    // return termina apenas esta execucao do loop().
    // O ESP32 volta imediatamente a executar o loop().

    if (comando == '\n' || comando == '\r' || comando == ' ') {
      return;
    }


    // --------------------------------------------------------
    // 13.5. Aceitar letras minusculas
    // --------------------------------------------------------

    // Os caracteres 'a' a 'z' sao convertidos
    // para maiusculas.
    //
    // Na codificacao ASCII, as letras minusculas
    // e maiusculas correspondentes diferem em 32.
    //
    // Assim, 'f' passa a 'F', por exemplo.
    //
    // Isto permite aceitar comandos escritos
    // em maiusculas ou minusculas.

    if (comando >= 'a' && comando <= 'z') {
      comando -= 32;
    }


    // --------------------------------------------------------
    // 13.6. Interpretar o comando recebido
    // --------------------------------------------------------

    // switch permite executar diferentes blocos
    // de codigo conforme o valor de comando.
    //
    // Cada case representa uma possibilidade.
    //
    // break termina a execucao desse case,
    // evitando continuar para os seguintes.

    switch (comando) {


        // ======================================================
        // COMANDO F - AVANCAR
        // ======================================================

      case 'F':

        // Antes de avancar, verificar a seguranca.
        //
        // Se existe um obstaculo ou o sensor
        // nao forneceu uma medicao valida,
        // nao autorizar o movimento.

        if (bloqueioFrontal) {

          pararMotores();

          Serial.println("AVANCO BLOQUEADO: OBSTACULO OU SENSOR");
        } else {

          // Ambos os motores avancam.
          //
          // 1 = sentido de avanco.
          //
          // Motor A: frente
          // Motor B: frente

          executarMovimento(1, 1);

          Serial.println("AVANCAR");
        }

        break;


        // ======================================================
        // COMANDO R - RECUAR
        // ======================================================

      case 'R':

        // Ambos os motores recuam.
        //
        // -1 = sentido de marcha-atras.
        //
        // O bloqueio frontal nao impede este comando,
        // porque recuar pode permitir afastar o veiculo
        // de um obstaculo detetado a frente.
        //
        // ATENCAO:
        // Ainda nao existe sensor de obstaculos traseiro.

        executarMovimento(-1, -1);

        Serial.println("RECUAR");

        break;


        // ======================================================
        // COMANDO E - VIRAR A ESQUERDA
        // ======================================================

      case 'E':

        // Para virar a esquerda:
        //
        // Motor A (direito): avanca.
        // Motor B (esquerdo): permanece parado.
        //
        // Esta combinacao produz uma viragem
        // atraves de tracao diferencial.
        //
        // Como existe avanco, precisamos de
        // verificar o bloqueio frontal.

        if (bloqueioFrontal) {

          pararMotores();

          Serial.println("ESQUERDA BLOQUEADA");
        } else {

          executarMovimento(1, 0);

          Serial.println("ESQUERDA");
        }

        break;


        // ======================================================
        // COMANDO D - VIRAR A DIREITA
        // ======================================================

      case 'D':

        // Para virar a direita:
        //
        // Motor A (direito): permanece parado.
        // Motor B (esquerdo): avanca.
        //
        // Tal como na viragem a esquerda,
        // existe um movimento frontal.
        //
        // Por isso, aplicamos o bloqueio de seguranca.

        if (bloqueioFrontal) {

          pararMotores();

          Serial.println("DIREITA BLOQUEADA");
        } else {

          executarMovimento(0, 1);

          Serial.println("DIREITA");
        }

        break;


        // ======================================================
        // COMANDO P - PARAR
        // ======================================================

      case 'P':

        // Parar ambos os motores.
        //
        // Este comando nao depende da distancia
        // medida pelo sensor.
        //
        // Deve estar sempre disponivel.
        //
        // A paragem e processada quando o ESP32
        // chega a esta parte do loop().

        pararMotores();

        Serial.println("PARAR");

        break;


        // ======================================================
        // COMANDO DESCONHECIDO
        // ======================================================

      default:

        // Se recebermos um caracter que nao corresponde
        // a nenhum dos cinco comandos previstos,
        // paramos os motores por precaucao.
        //
        // Exemplo: comando 'X'.

        pararMotores();

        Serial.println("COMANDO INVALIDO");

        break;
    }
  }
}

/*
 * ============================================================
 * RESUMO DO FUNCIONAMENTO
 * ============================================================
 *
 * 1. O ESP32 arranca e configura os pinos.
 *
 * 2. Os motores comecam parados.
 *
 * 3. O firmware mede periodicamente a distancia frontal.
 *
 * 4. Se a medicao for invalida, bloqueia o avanco.
 *
 * 5. Se houver um obstaculo a 20 cm ou menos,
 *    bloqueia o avanco.
 *
 * 6. Quando a distancia atingir pelo menos 25 cm,
 *    o avanco volta a ser permitido.
 *
 * 7. O utilizador envia um comando pelo Monitor Serie.
 *
 * 8. O ESP32 verifica o comando e, se necessario,
 *    consulta o estado da seguranca frontal.
 *
 * 9. O TB6612FNG recebe os sinais de direcao e PWM.
 *
 * 10. Os motores executam o movimento autorizado.
 *
 * 11. Ao fim de 300 ms, os motores param automaticamente.
 *
 * 12. Se surgir um obstaculo durante um movimento frontal,
 *     o ESP32 ordena a paragem.
 *
 * ============================================================
 * LIMITACOES DA VERSAO 0.4
 * ============================================================
 *
 * - Os movimentos duram no maximo 300 ms.
 * - Ainda nao existe controlo hold-to-move.
 * - Os comandos chegam pelo Monitor Serie.
 * - Ainda nao existe comunicacao Wi-Fi ou REST.
 * - Ainda nao existe controlo pelo dashboard.
 * - Os encoders LM393 ainda nao estao integrados.
 * - Ainda nao existe medicao real de velocidade.
 * - O sensor HC-SR04 deteta apenas obstaculos frontais.
 * - pulseIn() pode bloquear ate cerca de 30 ms.
 * - As ligacoes de potencia na breadboard sao provisorias.
 *
 * Esta versao representa uma base funcional de controlo
 * de motores e seguranca frontal, testada no prototipo.
 *
 * ============================================================
 */
