#!/bin/sh
# Teste de ponta a ponta com um video sintetico 256x128, 120 quadros.
set -e
D=teste_tmp; rm -rf $D; mkdir $D
W=256; H=128
./gerar_teste $D/arv.dat $D/raiz_prof.dat $D/ref.yuv $W $H 120
./achar_raiz $D/arv.dat $D/raiz_nova.dat
cmp $D/raiz_prof.dat $D/raiz_nova.dat && echo "raiz descoberta == raiz do professor"
./recuperar $D/arv.dat $D/rec.yuv > /dev/null && cmp $D/ref.yuv $D/rec.yuv && echo "recuperar (cache): arquivo identico"
./recuperar $D/arv.dat $D/rec2.yuv --raiz $D/raiz_prof.dat --original > /dev/null && cmp $D/ref.yuv $D/rec2.yuv && echo "recuperar (bmais_buscar original): arquivo identico"
./teste_video $D/arv.dat $D/raiz_prof.dat $D/ref.yuv $W $H
