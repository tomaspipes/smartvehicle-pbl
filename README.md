# smartvehicle-pbl

Projeto PBL do 5.º semestre de Engenharia Informática – SmartVehicle baseado em ESP32, IoT, Sistemas Distribuídos e Inteligência Artificial.

```text
Dashboard (navegador) ──HTTP──► backend Python (127.0.0.1:8000) ──Wi-Fi HTTP──► ESP32 (firmware v0.7)
                                      │                                          │
                                      └─► SQLite: telemetria + comandos           └─ HC-SR04 bloqueia o avanço localmente
```

## Estrutura

| Pasta | Conteúdo |
|---|---|
| `firmware/` | Firmware do ESP32 (`firmware.ino`): motores TB6612FNG, HC-SR04, API REST |
| `backend/` | Servidor Python: serve o dashboard, reencaminha pedidos para o ESP32 e guarda dados em SQLite |
| `dashboard/` | Interface web (HTML, CSS, JavaScript) |
| `docs/entrega-1/` | 1.ª entrega: proposta, requisitos e relatório de Engenharia de Software |
| `docs/entrega-2/` | 2.ª entrega: relatório (LaTeX), apresentação e documentação IoT |

## Arranque rápido

1. Abrir `firmware/firmware.ino` no Arduino IDE, substituir `CONFIGURAR_SSID` e `CONFIGURAR_PASSWORD`
   pela rede de 2,4 GHz, carregar e ver o IP no Serial Monitor (115200 baud).
2. Na raiz do projeto (Python 3, sem dependências):

   ```bash
   python backend/smartvehicle_server.py http://IP_DO_ESP32
   ```

3. Abrir <http://127.0.0.1:8000/?mode=esp32> e conduzir com WASD.

Sem carro, o dashboard tem um modo de demonstração (escolher "Demonstração local").

Instruções completas: [docs/entrega-2/iot/instrucoes_execucao.md](docs/entrega-2/iot/instrucoes_execucao.md).
Não publicar credenciais Wi-Fi reais no repositório.
