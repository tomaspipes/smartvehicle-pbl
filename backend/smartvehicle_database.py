import sqlite3
from pathlib import Path

# Base de dados na mesma pasta deste ficheiro
DB_PATH = Path(__file__).with_name("smartvehicle.db")


def inicializar_base_dados():
    with sqlite3.connect(DB_PATH) as ligacao:
        ligacao.execute("""
            CREATE TABLE IF NOT EXISTS telemetria (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                instante_utc TEXT NOT NULL,
                movimento TEXT NOT NULL,
                bloqueado INTEGER NOT NULL,
                distancia_cm REAL,
                velocidade_estimada_kmh REAL
            )
        """)

        ligacao.execute("""
            CREATE TABLE IF NOT EXISTS eventos_comando (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                instante_utc TEXT NOT NULL,
                throttle REAL NOT NULL,
                steering REAL NOT NULL,
                executado INTEGER NOT NULL
            )
        """)

def guardar_telemetria(
    movimento,
    bloqueado,
    distancia_cm,
    velocidade_estimada_kmh
):
    """Guarda uma leitura do SmartVehicle na base de dados."""

    from datetime import datetime, timezone

    instante = datetime.now(timezone.utc).isoformat(
        timespec="seconds"
    )

    with sqlite3.connect(DB_PATH) as ligacao:
        ligacao.execute(
            """
            INSERT INTO telemetria (
                instante_utc,
                movimento,
                bloqueado,
                distancia_cm,
                velocidade_estimada_kmh
            )
            VALUES (?, ?, ?, ?, ?)
            """,
            (
                instante,
                movimento,
                int(bloqueado),
                distancia_cm,
                velocidade_estimada_kmh
            )
        )


def consultar_telemetria(limite=20):
    """Devolve as leituras mais recentes do SmartVehicle."""

    limite = max(1, min(int(limite), 100))

    with sqlite3.connect(DB_PATH) as ligacao:
        linhas = ligacao.execute(
            """
            SELECT id, instante_utc, movimento, bloqueado,
                   distancia_cm, velocidade_estimada_kmh
            FROM telemetria
            ORDER BY id DESC
            LIMIT ?
            """,
            (limite,)
        ).fetchall()

    return [
        {
            "id": linha[0],
            "instante_utc": linha[1],
            "movimento": linha[2],
            "bloqueado": bool(linha[3]),
            "distancia_cm": linha[4],
            "velocidade_estimada_kmh": linha[5]
        }
        for linha in linhas
    ]

def guardar_evento_comando(throttle, steering, executado):
    """Regista um comando enviado ao SmartVehicle."""

    from datetime import datetime, timezone

    instante = datetime.now(timezone.utc).isoformat(
        timespec="seconds"
    )

    with sqlite3.connect(DB_PATH) as ligacao:
        ligacao.execute(
            """
            INSERT INTO eventos_comando (
                instante_utc,
                throttle,
                steering,
                executado
            )
            VALUES (?, ?, ?, ?)
            """,
            (
                instante,
                float(throttle),
                float(steering),
                int(executado)
            )
        )


def consultar_eventos_comando(limite=20):
    """Devolve os comandos mais recentes do SmartVehicle."""

    limite = max(1, min(int(limite), 100))

    with sqlite3.connect(DB_PATH) as ligacao:
        linhas = ligacao.execute(
            """
            SELECT id, instante_utc, throttle,
                   steering, executado
            FROM eventos_comando
            ORDER BY id DESC
            LIMIT ?
            """,
            (limite,)
        ).fetchall()

    return [
        {
            "id": linha[0],
            "instante_utc": linha[1],
            "throttle": linha[2],
            "steering": linha[3],
            "executado": bool(linha[4])
        }
        for linha in linhas
    ]


if __name__ == "__main__":
    inicializar_base_dados()
    print("Base de dados SQLite criada:", DB_PATH)
