# samples/

Este diretório tem logs prontos para demo.

- `sample_nginx.log`: o log pequeno original.
- `nginx_access_demo.log`: um log mais "real" com variações (IPv6, querystring, URL absoluta, picos de 5xx/4xx, espaços extras, linhas inválidas, etc.).

## Rodar no modo CLI

```bash
./build/logforge --in samples/nginx_access_demo.log --out out --top 10
```

## Rodar no modo métricas (/metrics)

```bash
./build/logforge --serve --in samples/nginx_access_demo.log --top 10 --port 8080 --refresh-ms 2000
curl -s http://localhost:8080/metrics | head
```
