# Caixas do assistente para impressora 3D

> ⚠️ **Ainda não testado.** Nenhuma destas peças foi impressa. As medidas foram conferidas só no computador, e parte delas veio de desenhos e fotos dos módulos. Confira as suas peças com uma régua ou paquímetro e imprima primeiro a peça de teste indicada.

Há duas opções, as duas para a placa de expansão ESP32-S3 de 8 x 8 cm, duas telas OLED de 0,96", microfone INMP441 redondo e alto-falante de 21 x 13 x 8 mm.

## Robô (pasta [robo](robo/))

![Robô](robo/robo.png)

12 arquivos STL e o passo a passo em [MONTAGEM.md](robo/MONTAGEM.md). Imprima primeiro a `4-frente-cabeca.stl`, para testar a tela e o microfone. **O corpo ainda pode mudar** para receber baterias.

## Caixa de mesa

![Caixa](caixa.png)

100 x 60 x 104 mm, em duas peças: `frente.stl` e `corpo.stl`. Imprima primeiro a `frente.stl`. A frente é presa por 4 parafusos M3 de cabeça chata, de 10 a 12 mm.

## Impressão

PLA, camada de 0,2 mm, 3 paredes, 15 a 20% de preenchimento, sem suporte e sem girar as peças. Pensado para uma mesa de 220 x 220 mm (Ender 3).

## Alimentação

Use só o cabo USB na entrada COM da ESP32. Nunca ligue a entrada redonda da placa de expansão junto com o USB.
