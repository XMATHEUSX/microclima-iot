#!/usr/bin/env bash
# Gera os PNG do PWA a partir dos SVG de public/icones (precisa do ImageMagick).
# Os PNG são versionados: rode de novo só se mudar o desenho.
set -euo pipefail
cd "$(dirname "$0")/../public/icones"
gerar() { magick -background none -density 384 "$1" -resize "$2x$2" -strip "$3"; }
gerar icone.svg 192 icone-192.png
gerar icone.svg 512 icone-512.png
gerar icone.svg 180 icone-180.png
gerar icone-mascara.svg 512 icone-mascara-512.png
gerar selo.svg 96 selo-96.png
# O iPhone não aplica transparência no ícone da tela inicial: fundo sólido.
magick icone-180.png -background '#24543b' -alpha remove -alpha off icone-180.png
ls -l *.png
