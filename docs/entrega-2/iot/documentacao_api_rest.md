# SmartVehicle — Documentação da API REST

## 1. Objetivo

O SmartVehicle utiliza uma API REST baseada em HTTP e JSON para permitir a comunicação entre o dashboard, o servidor Python e o microcontrolador ESP32.

O sistema permite controlar os motores, consultar o estado do veículo e aceder aos históricos armazenados na base de dados SQLite.

## 2. Arquitetura de comunicação

A comunicação está organizada em três componentes:

1. **ESP32:** controla os motores, consulta o sensor HC-SR04, calcula uma velocidade estimada e responde a pedidos HTTP.
2. **Servidor Python:** disponibiliza o dashboard, encaminha os pedidos para o ESP32 e gere a persistência de dados.
3. **Dashboard:** apresenta o estado do veículo e envia comandos de movimento através do servidor Python.

O servidor Python está configurado em `http://127.0.0.1:8000`.

O endereço IP do ESP32 é atribuído pela rede Wi-Fi local e deve ser configurado na variável de ambiente `SMARTVEHICLE_ESP32_URL` ou como argumento ao iniciar o servidor Python. Este endereço pode mudar entre sessões.

## 3. Endpoints disponíveis

| Método | Endpoint | Finalidade |
|---|---|---|
| GET | `/api/status` | Consultar o estado atual do veículo |
| POST | `/api/control` | Enviar comandos de movimento |
| GET | `/api/telemetria` | Consultar o histórico de telemetria |
| GET | `/api/comandos` | Consultar o histórico de comandos |

Os quatro endpoints estão disponíveis através do servidor Python. Os endpoints de estado e controlo são encaminhados para o ESP32.

## 4. GET /api/status

Consulta o estado atual do SmartVehicle.

**Exemplo de resposta do servidor Python:**

```json
{
  "movement": "stopped",
  "blocked": false,
  "obstacle": false,
  "distance_cm": 65.0,
  "speed_kmh": 0.0,
  "lights": false,
  "left": false,
  "right": false,
  "brake": true,
  "source": "wifi"
}
```

Os campos `distance_cm` e `speed_kmh` correspondem, respetivamente, à distância frontal medida e à velocidade estimada.

A velocidade é uma estimativa experimental e não uma medição calibrada do encoder.

O campo `obstacle` é calculado pelo servidor: fica `true` quando a distância medida é inferior a 40 cm, para o dashboard mostrar um aviso antes do bloqueio (20 cm), que é decidido pelo ESP32.

Os campos `lights`, `left` e `right` têm valores fixos (`false`), porque faróis e piscas ainda não existem no veículo. O campo `source` indica a origem dos dados (`wifi`).

**Respostas HTTP:** 200 em caso de sucesso; 502 quando o servidor não consegue consultar o ESP32.

## 5. POST /api/control

Envia comandos de movimento através de um corpo JSON.

**Exemplo de pedido:**

```json
{
  "throttle": 1,
  "steering": 0
}
```

O campo `throttle` representa o movimento longitudinal, enquanto `steering` representa a direção solicitada. Os valores aceites pelo firmware situam-se entre -1 e 1.

A implementação atual converte estes valores em comandos discretos. Nem todas as combinações são suportadas.

**Exemplo de comando executado:**

```json
{
  "recebido": true,
  "executado": true
}
```

**Exemplo de comando recusado por bloqueio frontal:**

```json
{
  "recebido": true,
  "executado": false
}
```

A recusa de execução por segurança pode ser devolvida com HTTP 200, porque o pedido foi recebido e processado corretamente.

O servidor também guarda os comandos processados com sucesso na tabela `eventos_comando`.

## 6. GET /api/telemetria

Consulta os registos de telemetria armazenados na base de dados SQLite.

**Exemplo:**

`GET /api/telemetria?limite=5`

O parâmetro opcional `limite` define quantos registos são devolvidos:

- Valor por defeito: 20.
- Intervalo permitido: 1 a 100.

**Exemplo de resposta:**

```json
{
  "registos": [
    {
      "id": 216,
      "instante_utc": "2026-12-06T20:39:39+00:00",
      "movimento": "stopped",
      "bloqueado": false,
      "distancia_cm": 86.0,
      "velocidade_estimada_kmh": 0.0
    }
  ]
}
```

Os registos são apresentados do mais recente para o mais antigo.

## 7. GET /api/comandos

Consulta o histórico de comandos guardados na tabela `eventos_comando`.

**Exemplo:**

`GET /api/comandos?limite=1`

Aplica-se o mesmo intervalo de 1 a 100 registos.

**Exemplo de resposta:**

```json
{
  "comandos": [
    {
      "id": 2,
      "instante_utc": "2026-12-06T22:01:09+00:00",
      "throttle": 1,
      "steering": 0,
      "executado": false
    }
  ]
}
```

O campo `executado` permite distinguir os comandos executados daqueles recusados pelo ESP32.

## 8. Tratamento de erros

| Código HTTP | Significado |
|---|---|
| 200 | Pedido processado com sucesso |
| 400 | Pedido ou parâmetro inválido |
| 404 | Rota não suportada, nos casos tratados pelo servidor |
| 500 | Erro interno na consulta do histórico |
| 502 | Falha de comunicação com o ESP32 |

Para as consultas de histórico, um limite inválido devolve:

```json
{
  "erro": "limite_invalido"
}
```

## 9. Persistência dos dados

O servidor Python utiliza SQLite para guardar:

- Telemetria recolhida aproximadamente a cada cinco segundos.
- Comandos processados pelo ESP32, incluindo recusas de execução por segurança.

A recolha periódica funciona independentemente de o dashboard estar aberto.

Os eventos de comando são guardados separadamente porque os movimentos podem durar menos do que o intervalo de recolha da telemetria.

## 10. Testes realizados

Foram validados os seguintes comportamentos:

- Consulta do estado real do ESP32.
- Envio e execução de um comando de paragem.
- Recusa de um comando de avanço perante um obstáculo.
- Apresentação da velocidade estimada no dashboard.
- Gravação automática de telemetria.
- Gravação de comandos executados e recusados.
- Consulta dos históricos através dos endpoints REST.
- Limitação do número de registos devolvidos.
- Rejeição de parâmetros `limite` inválidos.

## 11. Limitações conhecidas

A implementação atual é um protótipo académico em desenvolvimento.

A velocidade apresentada é estimada e não corresponde a uma medição calibrada pelo LM393. O controlo dos motores ainda utiliza comandos discretos e um limite temporal de segurança de 300 ms.

A autenticação de utilizadores, a proteção dos endpoints de controlo e outros requisitos de segurança aplicacional ainda não estão implementados nesta versão. O servidor Python encontra-se configurado para acesso local ao computador.
