<div align="center">

# LogForge Observability
**C++ log parser + métricas Prometheus + dashboard Grafana + Docker Compose (one-command demo)**

[![C++](https://img.shields.io/badge/C%2B%2B-17-blue.svg)](#)
[![CMake](https://img.shields.io/badge/CMake-build-success.svg)](#)
[![Docker](https://img.shields.io/badge/Docker-Compose-2496ED.svg)](#)
[![Prometheus](https://img.shields.io/badge/Prometheus-metrics-E6522C.svg)](#)
[![Grafana](https://img.shields.io/badge/Grafana-dashboard-F46800.svg)](#)

Transforme logs de acesso (ex.: Nginx) em **observabilidade real**: métricas em `/metrics`, **Prometheus raspando**, e **Grafana mostrando números vivos**.

</div>

---

## Visão rápida
- **App C++** expõe métricas em `GET /metrics` (formato Prometheus)
- **Prometheus** coleta essas métricas
- **Grafana** já vem com **dashboard provisionado** (JSON no repo)
- **samples/** contém logs reais e variações (inclui linhas inválidas) para provar robustez do parser

---

## O que este projeto faz na prática
Você aponta um arquivo de log (ex.: Nginx access log) e o LogForge:
1) **Lê e parseia** as linhas (incluindo variações e casos inválidos)
2) **Agrega** estatísticas (status codes, endpoints, latência, taxa de linhas inválidas, throughput)
3) **Publica métricas** em `/metrics`
4) Permite você ver tudo em **tempo real** num dashboard pronto

Isso é o tipo de coisa que grita “pipeline real” pra recrutador: performance + métricas + observabilidade + produto rodando.

---

## Stack
- C++ (parser + HTTP server + métricas)
- Prometheus
- Grafana
- Docker Compose

---

## Rotas e portas (padrão)
| Serviço | Porta | URL |
|---|---:|---|
| LogForge (métricas) | 8080 | http://localhost:8080/metrics |
| Prometheus | 9090 | http://localhost:9090 |
| Grafana | 3000 | http://localhost:3000 |

> Dica: em ambiente real, não exponha Prometheus e `/metrics` publicamente. Mantenha em rede interna/VPN.

---

## One-command demo (Docker)
Na raiz do repo:
```bash
docker compose up --build
```

Acesse:
- Grafana: http://localhost:3000 (login `admin` / senha `admin`)
- Prometheus: http://localhost:9090
- Métricas do app: http://localhost:8080/metrics

---

## Rodar sem Docker (local)
Build:
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build -j
```

Run (com loop de refresh para gerar série temporal no Grafana):
```bash
./build/logforge --serve --in samples/nginx_access_demo.log --top 10 --port 8080 --refresh-ms 2000
```

> Se você estiver com o Docker rodando, a porta 8080 pode estar ocupada. Use `--port 8081` (ou pare o Docker).

---

## Métricas expostas (exemplos)
O endpoint `/metrics` expõe métricas como:
- `logforge_runs_total` (quantas execuções/leituras)
- `logforge_total_lines_processed` (linhas processadas)
- `logforge_total_lines_parsed` (linhas parseadas com sucesso)
- `logforge_total_lines_invalid` (linhas inválidas)
- `logforge_total_status_total{code="200"}` (contagem por status code)
- `logforge_last_run_latency_ms{stat="p95"}` (p50/p95/p99 etc do último parse)
- `logforge_last_run_top_endpoint_total{endpoint="/api/items"}` (top endpoints)

---

## Dashboard Grafana (provisionado)
O dashboard já vem no repo e é provisionado automaticamente no container do Grafana.

Ele mostra:
- **Linhas processadas (total)**
- **Throughput (linhas/s)**
- **Taxa de linhas inválidas**
- **Latência p95/p99**
- **Status codes por taxa**
- **Top endpoints do último parse**

---

# Comprovação visual (prints reais)
> **Essas imagens são as evidências do sistema funcionando ponta a ponta**: app expondo `/metrics`, Prometheus raspando, Grafana renderizando o dashboard.

## Grafana exibindo números vivos (dashboard funcionando)
![Grafana dashboard mostrando métricas em tempo real](docs/img/grafana-dashboard.png)

## Prometheus confirmando scrape (target UP)
### `up` (gráfico)
![Prometheus query up (graph)](docs/img/prometheus-up-graph.png)

### `up` (tabela)
![Prometheus query up (table)](docs/img/prometheus-up-table.png)

## Endpoint `/metrics` “cuspindo” métricas (formato Prometheus)
![Endpoint /metrics com métricas do LogForge](docs/img/metrics-endpoint.png)

## Logs do Grafana indicando provisionamento ok
![Logs do Grafana com provisionamento finalizado](docs/img/grafana-logs.png)

---

## Estrutura do projeto
```txt
.
├─ src/                 # Parser, agregador, servidor HTTP, métricas
├─ samples/             # Logs reais e variações (inclui linhas inválidas)
├─ prometheus/          # config do Prometheus (scrape do /metrics)
├─ grafana/             # datasource + dashboard (provisionamento)
├─ docker-compose.yml   # stack: app + prometheus + grafana
├─ Dockerfile           # build do app C++
└─ README.md
```

---

## Troubleshooting

### 1) “permission denied” no Docker (`/var/run/docker.sock`)
Seu usuário não tem permissão no socket do Docker.
```bash
sudo usermod -aG docker $USER
newgrp docker
docker ps
```

### 2) “não foi possível iniciar o servidor HTTP na porta 8080”
A porta 8080 já está em uso (normalmente pelo docker-proxy).
Verifique:
```bash
sudo ss -ltnp | grep ':8080'
```
Soluções:
- pare o stack:
```bash
docker compose down
```
- ou use outra porta no modo local:
```bash
./build/logforge --serve --in samples/nginx_access_demo.log --top 10 --port 8081 --refresh-ms 2000
```

### 3) Erro do CMakeCache ao buildar no Docker
Se você compilou localmente e depois buildou no Docker, o `build/` do host pode “vazar” pro contexto.
Solução rápida:
```bash
rm -rf build
docker compose up --build
```
Recomendação: ter `.dockerignore` ignorando `build/`.

---

---

## Autor
**Miguel de Castilho Gengo**

Este projeto foi desenvolvido para demonstrar, na prática, um pipeline completo de **observabilidade** em cima de um parser de logs em **C++**: o app expõe métricas em **`/metrics`** (formato Prometheus), o **Prometheus** coleta automaticamente e o **Grafana** exibe tudo em um dashboard pronto (provisionado).  
Objetivo: mostrar domínio de **C++ moderno**, **CMake**, **Docker**, e boas práticas de **monitoramento** (throughput, latência p95/p99, taxa de erros e linhas inválidas).

---

