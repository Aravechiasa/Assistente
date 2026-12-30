# Robô assistente: impressão e montagem

> ⚠️ **Ainda não testado.** Nenhuma peça foi impressa ou montada. O corpo ainda pode mudar para receber baterias.

Impressora: Creality Ender 3 (mesa de 220 x 220 mm). Medidas do robô: 19,5 cm de altura, 12,8 cm de largura com os braços, 6,6 cm de profundidade nos pés.

## Peças para imprimir

PLA, camada de 0,2 mm, 3 paredes, 15% de preenchimento, **sem suporte e sem girar as peças**. Total: uns 230 g.

| Arquivo | Quantidade | Cor sugerida |
|---|---|---|
| 1-corpo | 1 | creme |
| 2-cabeca | 1 | creme |
| 3-frente-corpo | 1 | creme |
| 4-frente-cabeca | 1 | creme |
| 5-perna-2x | 2 | verde |
| 6-braco-direito | 1 | verde |
| 7-braco-esquerdo | 1 | verde |
| 8-orelha-2x | 2 | verde |
| 9-pescoco-2x | 2 | verde |
| 10-presilha-4x | 4 | qualquer |
| 11-mascara-rosto | 1 | preto |
| 12-moldura-peito | 1 | preto |

Imprima primeiro a **4-frente-cabeca** e teste a tela e o microfone. Só depois imprima o resto.

## O que comprar

- 8 parafusos M3 x 10 de cabeça chata (frentes)
- 4 parafusos M3 x 8 de cabeça redonda (presilhas da placa)
- 4 parafusos M3 x 16 de cabeça cilíndrica (pernas)
- Fios fêmea-fêmea: 20 cm no corpo e 30 cm para a cabeça
- Cola instantânea e fita dupla-face

Os parafusos abrem a rosca no próprio plástico. Aperte devagar e pare quando firmar.

## Montagem (sempre com a energia desligada)

1. Parafuse as pernas por baixo dos pés, com os M3 x 16.
2. Cole as duas metades do pescoço, lado liso com lado liso. Depois cole o pescoço no furo de cima do corpo e no furo de baixo da cabeça, com as duas frentes para o mesmo lado.
3. Cole os braços e as orelhas pelos pinos. Os braços ficam com a ponta de baixo para a frente.
4. Cole a máscara preta na frente da cabeça e a moldura preta na frente do corpo, alinhando as janelas.
5. Encaixe a ESP32 na placa de expansão. Coloque a placa no fundo do corpo, com o USB para baixo, e prenda com as 4 presilhas e os M3 x 8.
6. Encaixe a tela dos olhos e o microfone na frente da cabeça, com o furinho do som encostado no apoio. Prenda com fita ou um pingo de cola quente nas bordas, sem encostar no cabo flat.
7. Encaixe a segunda tela e o alto-falante na frente do corpo. As telas ficam com os pinos para cima.
8. Prenda o amplificador com fita dupla-face na parede lateral do corpo.
9. Passe os fios da cabeça pelo pescoço, um conector de cada vez, e ligue tudo. Afaste os fios da antena da ESP32, que é a ponta de cima da placa.
10. Ligue o cabo USB por baixo, na entrada COM, e teste tudo **antes** de fechar.
11. Feche as duas frentes com os M3 x 10.

## Ligações

| Peça | Pinos de sinal | Energia |
|---|---|---|
| Microfone | SCK 4, WS 5, SD 6 | 3V3 e GND (L/R no GND) |
| Amplificador | BCLK 15, LRC 16, DIN 7 | 5V e GND |
| Tela dos olhos | SDA 8, SCL 9 | 3V3 e GND |
| Segunda tela | SDA 17, SCL 18 | 3V3 e GND |

Use só o cabo USB. **Nunca ligue a entrada redonda da placa junto com o USB.**

## Medidas para conferir antes de imprimir o corpo

- Placa de expansão: no máximo 82,5 x 82,5 mm.
- Da face de baixo da placa até o centro do USB-C da ESP32: entre 12 e 19 mm.
