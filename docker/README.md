# Ambiente Docker — ESP32-Bit-Pirate

Ambiente de build/test PlatformIO completo e isolado, sem tocar na instalação local.
Branch dedicada: nada aqui interfere no firmware ou no CI do projeto.

## O que tem dentro

- `python:3.12-slim` + build-essential (gcc p/ os native-tests) + git + usbutils
- PlatformIO Core (atualizado no build da imagem)
- Target `full` (padrão): plataforma **pioarduino 55.03.37** + toolchains **ESP32-S3 (xtensa)** e **ESP32-C6 (riscv)** + frameworks Arduino já pré-instalados na imagem (~4 GB)
- Entrypoint semeia o cache `/pio` no volume `pio_home` na primeira execução; builds seguintes não baixam nada

## Uso (a partir da raiz do repo)

PowerShell / bash:

```bash
cd docker
docker compose build            # primeira vez apenas (demora)

# Testes unitários nativos (mesmo gate do CI)
docker compose run --rm pio pio test -e native-tests

# Build do firmware para uma board específica
docker compose run --rm pio pio run -e s3-devkit
docker compose run --rm pio pio run -e cardputer

# Shell interativo no ambiente
docker compose run --rm pio bash
```

## Flash do dispositivo

O container é para **build/test**. Para gravar:

- **Windows/macOS**: rode `pio run -e <env> -t upload` no host (PlatformIO instalado) apontando para a porta COM/USB.
- **Linux**: descomente o bloco `devices:` no `docker-compose.yml`, ajuste o caminho (`/dev/ttyACM0`, `/dev/ttyUSB0`) e use o próprio container. Adicione seu usuário ao grupo `dialout` se necessário.

## Cache

| Volume      | Conteúdo                                  |
|-------------|-------------------------------------------|
| `pio_home`  | toolchains, frameworks, cache de downloads |
| `pio_build` | objetos incrementais do projeto (`.pio/`)  |

Para resetar tudo: `docker compose down -v`.

## Notas

- Imagem `full` ≈ 4 GB; se preferir a enxuta (baixa pacotes no primeiro uso), troque `target: full` por `target: base` no `docker-compose.yml`.
- Não coloque tokens/chaves na imagem nem no compose. Credenciais de rede Wi-Fi ficam apenas no seu `platformio.ini` local/secrets, nunca versionadas.
