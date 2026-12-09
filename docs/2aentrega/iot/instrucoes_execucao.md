# SmartVehicle — Instruções de instalação e execução

## 1. Componentes

O projeto SmartVehicle integra:

- **ESP32:** firmware de controlo dos motores e leitura dos sensores.
- **Backend Python:** servidor HTTP, API REST e recolha automática de telemetria.
- **SQLite:** armazenamento local de telemetria e eventos de comando.
- **Dashboard:** interface web desenvolvida em HTML, CSS e JavaScript.

## 2. Requisitos

- Python 3 instalado.
- Arduino IDE com suporte para a placa ESP32 e a biblioteca ArduinoJson.
- Computador e ESP32 ligados à mesma rede local de 2,4 GHz.
- Firmware configurado com as credenciais Wi-Fi da rede.
- Navegador Chrome ou Edge.

O backend utiliza apenas módulos da biblioteca padrão do Python, sem dependências externas.

## 3. Estrutura dos ficheiros

```text
smartvehicle-pbl/
├── backend/
│   ├── smartvehicle_server.py
│   └── smartvehicle_database.py
├── dashboard/
│   ├── index.html
│   ├── css/style.css
│   └── js/app.js
├── firmware/
│   └── firmware.ino
├── docs/
└── .gitignore
```

## 4. Configuração do ESP32

1. Abrir `firmware/firmware.ino` no Arduino IDE.
2. Substituir `CONFIGURAR_SSID` e `CONFIGURAR_PASSWORD` pelas credenciais da rede local.
3. Selecionar a placa e a porta corretas.
4. Compilar e carregar o firmware para o ESP32.
5. Abrir o Serial Monitor a 115200 baud e identificar o endereço IP atribuído ao ESP32.

Não publicar credenciais reais no GitHub: depois de carregar o firmware, repor os valores `CONFIGURAR_*` antes de fazer commit.

## 5. Iniciar o servidor Python

Na raiz do projeto, indicar o endereço IP apresentado no Serial Monitor:

```bash
python backend/smartvehicle_server.py http://IP_DO_ESP32
```

Em alternativa, definir a variável de ambiente `SMARTVEHICLE_ESP32_URL`.

PowerShell (Windows):

```powershell
$env:SMARTVEHICLE_ESP32_URL = "http://IP_DO_ESP32"
py .\backend\smartvehicle_server.py
```

Linux / macOS:

```bash
SMARTVEHICLE_ESP32_URL=http://IP_DO_ESP32 python3 backend/smartvehicle_server.py
```

Aceder ao dashboard em <http://127.0.0.1:8000/?mode=esp32> (o parâmetro `mode=esp32` seleciona logo a ligação ao veículo).

Para terminar o servidor, pressionar `Ctrl + C`.

## 6. Endpoints REST

| Método | Endpoint | Função |
|---|---|---|
| GET | `/api/status` | Estado atual do veículo |
| POST | `/api/control` | Envio de comandos |
| GET | `/api/telemetria` | Histórico de telemetria |
| GET | `/api/comandos` | Histórico de comandos |

As respostas são disponibilizadas em JSON.

## 7. Base de dados

O módulo `smartvehicle_database.py` cria automaticamente a base de dados SQLite, caso ainda não exista.

O ficheiro `smartvehicle.db` é armazenado na pasta `backend/` e está excluído do Git pelo `.gitignore`.

As tabelas implementadas são `telemetria` e `eventos_comando`.

## 8. Limitações

- A velocidade é estimada experimentalmente e não corresponde a uma medição calibrada do encoder.
- O controlo depende da comunicação Wi-Fi local com o ESP32.
- A autenticação de utilizadores ainda não está implementada.
- O armazenamento SQLite é local, não sendo ainda uma solução Cloud.
- Sem comunicação com o ESP32, a consulta do estado em tempo real não fica disponível.

## 9. Documentação complementar

Consultar [documentacao_base_dados.md](documentacao_base_dados.md) e [documentacao_api_rest.md](documentacao_api_rest.md) para a descrição das tabelas e do protocolo de comunicação.
