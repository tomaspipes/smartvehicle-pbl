# SmartVehicle — Estrutura da Base de Dados

## 1. Objetivo

O SmartVehicle utiliza uma base de dados relacional SQLite para armazenar o histórico da telemetria do veículo e dos comandos enviados através da API REST.

A base de dados encontra-se no ficheiro `smartvehicle.db` e é gerida pelo módulo Python `smartvehicle_database.py`.

## 2. Tabela `telemetria`

Armazena leituras periódicas do estado do SmartVehicle.

| Campo | Tipo SQLite | Descrição |
|---|---|---|
| `id` | INTEGER PRIMARY KEY AUTOINCREMENT | Identificador único do registo |
| `instante_utc` | TEXT NOT NULL | Data e hora da recolha em UTC |
| `movimento` | TEXT NOT NULL | Último movimento identificado pelo servidor, ou `stopped` |
| `bloqueado` | INTEGER NOT NULL | Estado de bloqueio frontal: 0 = não bloqueado, 1 = bloqueado |
| `distancia_cm` | REAL | Distância frontal medida pelo HC-SR04, em centímetros |
| `velocidade_estimada_kmh` | REAL | Velocidade estimada do veículo, em km/h |

A recolha é efetuada automaticamente pelo servidor Python, aproximadamente a cada cinco segundos, independentemente de o dashboard estar aberto.

Os campos de distância e velocidade podem assumir `NULL` quando a informação não estiver disponível.

## 3. Tabela `eventos_comando`

Armazena os comandos enviados ao ESP32 e a indicação de execução devolvida pelo veículo.

| Campo | Tipo SQLite | Descrição |
|---|---|---|
| `id` | INTEGER PRIMARY KEY AUTOINCREMENT | Identificador único do comando |
| `instante_utc` | TEXT NOT NULL | Data e hora do registo em UTC |
| `throttle` | REAL NOT NULL | Valor solicitado de aceleração ou movimento longitudinal |
| `steering` | REAL NOT NULL | Valor solicitado de direção |
| `executado` | INTEGER NOT NULL | Resultado: 0 = não executado, 1 = executado |

Os comandos são registados após uma resposta HTTP bem-sucedida do ESP32. Uma recusa por bloqueio frontal é registada com `executado = 0`.

## 4. Relação entre tabelas

As tabelas `telemetria` e `eventos_comando` são independentes e não possuem chaves estrangeiras.

A primeira guarda observações periódicas do estado do veículo; a segunda regista eventos de comando. Esta separação permite conservar os comandos mesmo quando a periodicidade da telemetria não é suficiente para captar movimentos de curta duração.

## 5. Tecnologias utilizadas

- **SQLite:** persistência local dos dados.
- **Python:** gestão da base de dados e recolha automática.
- **HTTP/REST e JSON:** comunicação entre o ESP32, o servidor e o dashboard.
- **ESP32:** controlo dos motores e aquisição dos dados dos sensores.

## 6. Validação realizada

Foram realizados testes que confirmaram:

- Criação das duas tabelas SQLite.
- Gravação de telemetria real do HC-SR04.
- Recolha periódica com intervalos observados de aproximadamente cinco segundos.
- Registo de um comando executado.
- Registo de um comando de avanço recusado por bloqueio frontal.
- Consulta do histórico de telemetria e de comandos através de endpoints REST.
- Limitação do número de registos devolvidos e rejeição de limites inválidos.
