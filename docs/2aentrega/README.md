# SmartVehicle — Milestone 2

## Computação Física e IoT

**Projeto:** SmartVehicle
**Curso:** Engenharia Informática — 3.º ano
**Ano letivo:** 2026/2027
**Entrega IoT:** 8 de janeiro de 2027 (não avaliada)

## Conteúdo desta pasta

| Ficheiro | Descrição |
|---|---|
| `relatorio-latex/` | Relatório em LaTeX (`main.tex` + `figuras/`) |
| `relatorio-overleaf.zip` | O mesmo relatório, pronto a importar no Overleaf (New Project → Upload Project) |
| `smart-vehicle.pptx` | Apresentação |
| `roteiro_apresentacao.docx` | Roteiro da apresentação, com perguntas prováveis e checklist da demonstração |
| `iot/` | Documentação da API REST, da base de dados e instruções de execução |

## 1. Objetivo

Documentar a estrutura da base de dados do servidor e o protocolo REST utilizados na comunicação com o SmartVehicle.

O sistema integra um microcontrolador ESP32, sensores, atuadores, um servidor Python e um dashboard web.

## 2. Arquitetura

O ESP32 disponibiliza informação sobre o estado do veículo através de HTTP/JSON.

O servidor Python consulta periodicamente o ESP32, armazena a telemetria numa base de dados SQLite e disponibiliza uma API REST ao dashboard.

O dashboard permite consultar o estado do veículo e enviar comandos de movimento.

## 3. Base de dados

A implementação utiliza SQLite, com duas tabelas:

- **`telemetria`** — regista periodicamente o estado do veículo, a distância frontal e a velocidade estimada.
- **`eventos_comando`** — regista os comandos enviados e o resultado da sua execução.

A recolha de telemetria ocorre aproximadamente a cada cinco segundos.

[Consultar documentação da base de dados](iot/documentacao_base_dados.md)

## 4. Protocolo REST

| Método | Endpoint | Finalidade |
|---|---|---|
| GET | `/api/status` | Consultar o estado atual |
| POST | `/api/control` | Enviar comandos ao veículo |
| GET | `/api/telemetria` | Consultar histórico da telemetria |
| GET | `/api/comandos` | Consultar histórico dos comandos |

[Consultar documentação da API REST](iot/documentacao_api_rest.md)

## 5. Implementação e validação

Foram realizados testes de comunicação entre o ESP32 e o servidor Python, consulta de estado, recolha periódica de dados e armazenamento SQLite.

Foi igualmente validado o carregamento do dashboard a partir da estrutura do repositório do grupo.

## 6. Limitações

A velocidade é estimada experimentalmente. A base de dados está atualmente alojada no computador que executa o servidor, não numa plataforma Cloud.

A autenticação de utilizadores ainda não está implementada.

## 7. Código e execução

O código está organizado nas pastas `backend/`, `dashboard/` e `firmware/` da raiz do projeto.

[Consultar instruções de instalação e execução](iot/instrucoes_execucao.md)

## 8. Estado

Esta documentação corresponde à implementação e aos testes realizados até dezembro de 2026. A integração final e o desenvolvimento das restantes funcionalidades continuam em curso.
