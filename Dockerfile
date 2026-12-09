# Imagen de compilacion de los firmwares: arm-none-eabi-gcc + make + el HAL de ST ya descargado.
#   docker build -t aetel-fw .
#   docker run --rm -v "$PWD":/work -u $(id -u):$(id -g) aetel-fw                          # make world: todo a prebuilt/
#   docker run --rm -v "$PWD":/work -u $(id -u):$(id -g) aetel-fw make PROJECT=analog-demo TARGET=l432
# El codigo de terceros queda dentro de la imagen (/opt/third_party), no en tu repositorio.
FROM ubuntu:24.04

RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
	gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib \
	make git ca-certificates python3 gcc libc6-dev \
	&& rm -rf /var/lib/apt/lists/*

ENV THIRD_PARTY=/opt/third_party
COPY scripts/fetch.sh /tmp/fetch.sh
RUN sh /tmp/fetch.sh && rm /tmp/fetch.sh

WORKDIR /work
CMD ["make", "world"]
