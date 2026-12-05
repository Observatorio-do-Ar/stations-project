#!/bin/bash

# Verifica se exatamente 6 argumentos foram passados
if [ "$#" -ne 6 ]; then
    echo "Uso: $0 <IP> <PORTA> <CAMINHO_CERTIFICADO> <USUARIO> <SENHA> <PASTA_DESTINO>"
    echo "Exemplo: $0 172.16.28.193 8883 ./certs/ca-respira.crt u_x \"x\" ./fotos_recebidas"
    exit 1
fi

# Atribui os argumentos a variáveis legíveis
HOST="$1"
PORTA="$2"
CERT="$3"
USUARIO="$4"
SENHA="$5"
PASTA_DESTINO="${6%/}" # Remove a barra '/' do final, caso o usuário tenha digitado

# Verifica se o arquivo de certificado existe
if [ ! -f "$CERT" ]; then
    echo "Erro: Arquivo de certificado não encontrado em '$CERT'"
    exit 1
fi

# Cria a pasta de destino caso ela não exista
mkdir -p "$PASTA_DESTINO"
if [ $? -ne 0 ]; then
    echo "Erro: Não foi possível criar ou acessar a pasta '$PASTA_DESTINO'"
    exit 1
fi

# Loop para receber as 5 fotos
for i in {1..5}; do
    ARQUIVO_SAIDA="${PASTA_DESTINO}/foto_${i}.jpg"
    echo "Aguardando foto $i..."
    
    mosquitto_sub -h "$HOST" -p "$PORTA" --cafile "$CERT" -u "$USUARIO" -P "$SENHA" -t 'respira/#' -C 1 -N > "$ARQUIVO_SAIDA"
    
    # Verifica se o comando mosquitto_sub executou sem erro
    if [ $? -eq 0 ]; then
        echo "Foto $i salva em: $ARQUIVO_SAIDA"
    else
        echo "Erro ao receber a foto $i. Encerrando."
        exit 1
    fi
done

echo "Processo concluído! Todas as fotos foram salvas em '$PASTA_DESTINO'."
