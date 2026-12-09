
# SmartVehicle - Servidor local de integracao
# Dashboard HTTP + API REST do ESP32

import json
import urllib.request
import urllib.error
import time
import threading
import os
import sys
from pathlib import Path
from functools import partial
from urllib.parse import parse_qs, urlsplit
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer

from smartvehicle_database import (
    inicializar_base_dados,
    guardar_telemetria,
    consultar_telemetria,
    guardar_evento_comando,
    consultar_eventos_comando
)


# Endereco do ESP32: argumento da linha de comandos
# ou variavel de ambiente SMARTVEHICLE_ESP32_URL.
ESP32_URL = (
    sys.argv[1] if len(sys.argv) > 1
    else os.environ.get("SMARTVEHICLE_ESP32_URL", "")
).strip().rstrip("/")

if not ESP32_URL:
    raise SystemExit(
        "Indique o endereco do ESP32, por exemplo:\n"
        "  python backend/smartvehicle_server.py http://192.168.1.131\n"
        "ou defina a variavel SMARTVEHICLE_ESP32_URL."
    )

# Distancia (cm) a partir da qual o dashboard mostra o aviso de obstaculo.
# O bloqueio propriamente dito (20 cm) e decidido pelo ESP32.
DISTANCIA_AVISO_CM = 40


# Garantir que a base de dados e a tabela existem
inicializar_base_dados()


# ============================================================
# RECOLHA AUTOMATICA DE TELEMETRIA
# ============================================================

def recolher_telemetria(servidor_http):
    while True:
        try:
            # Consultar diretamente o ESP32
            with urllib.request.urlopen(
                ESP32_URL + "/api/status",
                timeout=1.5
            ) as resposta:
                estado = json.load(resposta)

            bloqueado = estado["bloqueioFrontal"]
            ativo = estado["movimentoAtivo"]

            # Validar os estados recebidos
            if type(bloqueado) is not bool or type(ativo) is not bool:
                raise ValueError("Estado invalido do ESP32")

            # Recuperar o ultimo comando de movimento
            movimento = (
                servidor_http.ultimo_movimento
                if ativo else "stopped"
            )

            # Guardar a leitura na base de dados SQLite
            guardar_telemetria(
                movimento=movimento,
                bloqueado=bloqueado,
                distancia_cm=estado.get("distanciaFrontalCm"),
                velocidade_estimada_kmh=estado.get(
                    "velocidadeEstimadaKmh"
                )
            )

        except (OSError, ValueError, KeyError) as erro:
            print("Telemetria indisponivel:", erro)

        # Intervalo entre recolhas
        time.sleep(5)

class SmartVehicleHandler(SimpleHTTPRequestHandler):

    # Enviar uma resposta JSON ao navegador.
    def enviar_json(self, codigo, dados):
        conteudo = json.dumps(dados).encode("utf-8")

        self.send_response(codigo)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(conteudo)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(conteudo)

    # Consultar o estado real do ESP32.

    def do_GET(self):

        # Consultar o historico de comandos
        if self.path.split("?")[0] == "/api/comandos":
            try:
                parametros = parse_qs(urlsplit(self.path).query)
                limite = int(parametros.get("limite", ["20"])[0])

                if not 1 <= limite <= 100:
                    raise ValueError("Limite fora do intervalo")

                self.enviar_json(200, {
                    "comandos": consultar_eventos_comando(limite)
                })

            except ValueError:
                self.enviar_json(400, {
                    "erro": "limite_invalido"
                })

            except Exception as erro:
                print("Erro ao consultar comandos:", erro)
                self.enviar_json(500, {
                    "erro": "falha_consulta_comandos"
                })

            return
        
        # Consultar o historico guardado no SQLite
        if self.path.split("?")[0] == "/api/telemetria":
            try:
                parametros = parse_qs(urlsplit(self.path).query)
                limite = int(parametros.get("limite", ["20"])[0])

                if not 1 <= limite <= 100:
                    raise ValueError("Limite fora do intervalo")

                self.enviar_json(200, {
                    "registos": consultar_telemetria(limite)
                })

            except ValueError:
                self.enviar_json(400, {
                    "erro": "limite_invalido"
                })

            except Exception as erro:
                print("Erro ao consultar telemetria:", erro)
                self.enviar_json(500, {
                    "erro": "falha_consulta_telemetria"
                })

            return

        # Restantes caminhos: ficheiros do dashboard
        if self.path.split("?")[0] != "/api/status":
            return super().do_GET()

        try:
            with urllib.request.urlopen(
                ESP32_URL + "/api/status", timeout=1.5
            ) as resposta:
                estado = json.load(resposta)

            bloqueado = estado["bloqueioFrontal"]
            ativo = estado["movimentoAtivo"]

            if type(bloqueado) is not bool or type(ativo) is not bool:
                raise ValueError("Estado invalido")

            distancia = estado.get("distanciaFrontalCm")

            # Adaptar os nomes dos campos ao dashboard.
            # Luzes e piscas ainda nao existem no veiculo.
            self.enviar_json(200, {
                "movement": (
                    self.server.ultimo_movimento
                    if ativo else "stopped"
                ),
                "blocked": bloqueado,
                "obstacle": (
                    distancia is not None
                    and distancia < DISTANCIA_AVISO_CM
                ),
                "distance_cm": distancia,
                "speed_kmh": estado.get("velocidadeEstimadaKmh"),
                "lights": False,
                "left": False,
                "right": False,
                "brake": not ativo,
                "source": "wifi"
            })

        except Exception as erro:
            print("Erro ao consultar ESP32:", erro)
            self.enviar_json(502, {"erro": "esp32_indisponivel"})

    # Encaminhar comandos de controlo para o ESP32.
    def do_POST(self):

        if self.path != "/api/control":
            self.enviar_json(404, {"erro": "rota_desconhecida"})
            return

        tamanho = int(self.headers.get("Content-Length", "0"))

        if tamanho < 1 or tamanho > 128:
            self.enviar_json(400, {"erro": "pedido_invalido"})
            return

        corpo = self.rfile.read(tamanho)

        try:
            pedido = urllib.request.Request(
                ESP32_URL + "/api/control",
                data=corpo,
                headers={"Content-Type": "application/json"},
                method="POST"
            )

            with urllib.request.urlopen(
                pedido, timeout=1.5
            ) as resposta:
                resultado = json.load(resposta)

            # Guardar a direcao para apresentar no dashboard.
            movimento = "stopped"

            if resultado.get("executado") is True:
                comando = json.loads(corpo)
                throttle = comando.get("throttle", 0)
                steering = comando.get("steering", 0)

                if throttle < 0 and steering == 0:
                    movimento = "reverse"
                elif steering < 0:
                    movimento = "left"
                elif steering > 0:
                    movimento = "right"
                elif throttle > 0:
                    movimento = "forward"

            self.server.ultimo_movimento = movimento

            self.enviar_json(200, resultado)


            # Registar o comando na base de dados
            # sem interferir com a resposta ao dashboard.
            try:
                comando_registo = json.loads(corpo)

                guardar_evento_comando(
                    throttle=comando_registo["throttle"],
                    steering=comando_registo["steering"],
                    executado=resultado.get("executado") is True
                )

            except Exception as erro:
                print("Erro ao guardar comando:", erro)

        except urllib.error.HTTPError as erro:
            self.enviar_json(erro.code, {"erro": "comando_rejeitado"})

        except Exception as erro:
            print("Erro ao enviar comando:", erro)
            self.enviar_json(502, {"erro": "esp32_indisponivel"})


# Pasta do dashboard no repositorio do projeto.
DASHBOARD_DIR = Path(__file__).resolve().parent.parent / "dashboard"

# Servidor disponivel apenas neste computador.
servidor = ThreadingHTTPServer(
    ("127.0.0.1", 8000),
    partial(SmartVehicleHandler, directory=str(DASHBOARD_DIR))
)


servidor.ultimo_movimento = "stopped"


# Iniciar a recolha de telemetria em paralelo
thread_telemetria = threading.Thread(
    target=recolher_telemetria,
    args=(servidor,),
    daemon=True
)

thread_telemetria.start()

print("Recolha automatica de telemetria iniciada.")


print("SmartVehicle Dashboard: http://127.0.0.1:8000/")
print("ESP32:", ESP32_URL)
print("Prima Ctrl+C para terminar.")

try:
    servidor.serve_forever()
except KeyboardInterrupt:
    print("\nServidor terminado.")
