# stations-project

Firmware da estação de medição meteorológica e de qualidade do ar do
Observatório do Ar, para ESP32-S3 com câmera. A estação mede, fotografa e
publica os dados por MQTT em um broker, de onde os dados públicos são obtidos.

Parte embarcada do Observatório do Ar (grupo Respira Amazonia), um Trabalho de
Conclusão de Curso (TCC) desenvolvido na Universidade Federal do Pará (UFPA),
no laboratório LAAI.

**Estado:** alpha. Versão atual: `0.1.0-alpha.1`, o conjunto de componentes
migrado do projeto de protótipos `camera_stream`.

## Onde este repositório se encaixa

Este repositório contém **somente a parte embarcada** (o firmware) do
Observatório do Ar, um sistema maior desenvolvido como TCC:

| Parte | Onde está |
|---|---|
| Firmware da estação | este repositório |
| Broker MQTT, que recebe e distribui os dados (operado em uma máquina virtual da UFPA) | fora deste repositório |
| Modelagem e impressão 3D | repositório próprio |
| Documentação e hardware (PCB) | repositório próprio|

Os dados são públicos, mas só podem ser obtidos a partir do broker. Quem
reproduzir a estação pode apontar o firmware para o próprio broker (veja
[Configuração](#configuração)) e ser dono dos seus dados.

## O que o firmware faz

- Conecta ao Wi-Fi em modo estação, com reconexão automática.
- Sincroniza o relógio por SNTP e informa se a hora pode ser usada.
- Lê temperatura e umidade (SHT30) e material particulado (sensor D7).
- Captura imagens com a câmera OV5640, com foco automático.
- Serializa as medições em JSON e publica por MQTT sobre TLS, com
  confirmação de entrega.

## Hardware

- ESP32-S3 com câmera, flash de 16 MB e PSRAM octal de 8 MB.
- Câmera OV5640.
- SHT30 no barramento I2C. O pino SDA é configurável; o
  `sdkconfig.defaults` usa o GPIO 48 (PCB atual) no lugar do padrão do
  Kconfig do `i2c_bus`.
- Sensor de material particulado D7.

## Componentes

| Componente | Função |
|---|---|
| `wifi_station` | Conexão Wi-Fi em modo estação, reconexão automática e modo de economia de energia. |
| `clock_sync` | Sincroniza o relógio por SNTP. `clock_sync_get_time_ref()` devolve o instante atual, o da última sincronização e se a leitura é confiável. |
| `mqtt_service` | Cliente MQTT sobre TLS, com confirmação de entrega (ACK) e QoS configurável. |
| `camera_service` | Driver da câmera, captura de quadros, foco automático e orientação da imagem. |
| `camera_mqtt_channel` | Envia os quadros da câmera pelo MQTT. |
| `monitoring_mqtt_channel` | Publica as medições dos sensores pelo MQTT. |
| `json_serializer` | Serializa as medições em JSON. |
| `i2c_bus` | Barramento I2C compartilhado entre os sensores. |
| `sht30_component` | Temperatura e umidade. |
| `d7_component` | Material particulado. |

## Como compilar

Requer o [ESP-IDF](https://docs.espressif.com/projects/esp-idf/) v6.1.

```
git clone https://github.com/Observatorio-do-Ar/stations-project.git
cd stations-project
idf.py set-target esp32s3
idf.py build
idf.py -p <PORTA> flash monitor
```

## Configuração

A configuração fica em dois arquivos:

- `sdkconfig.defaults`: está no repositório e guarda o que o projeto precisa
  para compilar (alvo, flash, partições, PSRAM, SNTP, versão, componentes
  ligados).
- `sdkconfig.defaults.local`: arquivo pessoal, **ignorado pelo git**, para
  as credenciais e os dados do seu ambiente. Crie-o na raiz **antes** do
  `idf.py set-target`. Quando existe, é lido depois do
  `sdkconfig.defaults`, e o que está nele prevalece.

Exemplo de `sdkconfig.defaults.local`:

```
CONFIG_WIFI_STA_SSID="nome-da-rede"
CONFIG_WIFI_STA_PASSWORD="senha-da-rede"
CONFIG_MQTT_BROKER_URI="mqtts://broker.exemplo:8883"
CONFIG_MQTT_USERNAME="usuario"
CONFIG_MQTT_USERNAME_PASSWORD="senha"
CONFIG_MQTT_CLIENT_ID="estacao_01"
```

O `CONFIG_MQTT_CLIENT_ID` identifica a estação. O certificado da CA do broker
está em `certs/ca-respira.crt`.

Sem o arquivo `.local`, o projeto compila com valores de teste, entre eles
um broker de testes público. Qualquer pessoa pode ler o que for publicado
nele, inclusive as fotos.

O `sdkconfig` só é gerado a partir desses arquivos quando não existe. Se você
mudar um deles depois de compilar, apague o `sdkconfig` ou rode
`idf.py set-target esp32s3` de novo.

As demais opções ficam em `idf.py menuconfig`, nos menus de cada componente.
A versão do firmware fica em *Application manager → Project version*.

## Testes

Cada componente com testes tem uma pasta `test_apps/`, que é um projeto
ESP-IDF independente. Exemplo:

```
cd components/json_serializer/test_apps
idf.py set-target esp32s3
idf.py build
idf.py -p <PORTA> flash monitor
```

Alguns testes usam Wi-Fi e MQTT e podem precisar das mesmas credenciais
locais. Os `test_apps` ainda não têm `sdkconfig.defaults` próprios.

## Estrutura

```
components/   componentes do firmware (cada um com Kconfig e, quando há, test_apps/)
main/         aplicação principal (hoje camera_stream.c, usado para testar os componentes)
partitions/   tabela de partições de 16 MB, com OTA
certs/        certificado da CA do broker
scripts/      utilitários, como recv_5_img.sh (recebe fotos pelo MQTT)
```
## Contribuindo

- Commits no formato `tipo(escopo): descrição`, por exemplo
  `feat(clock_sync): ...` ou `fix(wifi_station): ...`.
- Pull requests são mergeados com **Create a merge commit**, para preservar
  o histórico.
- Nunca commite credenciais. O `sdkconfig.defaults.local` já está no
  `.gitignore`.

## Licença

Distribuído sob a licença [Apache-2.0](LICENSE). Os avisos de autoria e de
origem do projeto estão no arquivo [NOTICE](NOTICE) e devem ser mantidos nas
obras derivadas.
