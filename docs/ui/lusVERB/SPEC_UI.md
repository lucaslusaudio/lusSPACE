# lusVERB — especificação da interface (v1, 12/12/2026)

Direção escolhida pelo Lucas: **B · Linha do tempo**. Mockup interativo no canvas
"lusVERB — interface" (claude.ai, privado do Lucas). Esta pasta tem tudo o que é preciso para
implementar sem abrir o canvas:

- `telas/`: fotos do mockup (B principal, Room de 0,32 s, Advanced aberto). A fonte que aparece nas fotos
  é a reserva do navegador; no plugin a fonte é a Satoshi.
- `mockup/`: o código do mockup. `draw_timeline.js` é o desenho da área visual, que pode ser portado quase
  linha a linha para `juce::Graphics`. `common.js` tem as faixas, os formatos e os textos de ajuda.
  `template.html` tem o layout em px. `Main.dc.html` é a tela B montada.
- O `model()` e a voz simulada do mockup são **de mentira**: no plugin, tudo o que a área visual desenha
  vem do motor (lista em "Dados que o motor entrega").

## Base visual

A do **lusLAYERS** (`lusLAYERS/Source/ui/Theme.h`): reaproveitar o Theme, as pílulas, o slider grande,
o painel Advanced e a barra de ajuda. **Rótulos em maiúsculas espaçadas, como no lusLAYERS** (decisão de
12/12; o lusRACK usa só a inicial maiúscula, e a série espacial segue o lusLAYERS). Textos da interface
em inglês.

- Fundo: gradiente radial #1B1B1B → #131313 → #0E0E0E, com granulado leve.
- Cartão dos controles #171717; pílulas #1A1A1A; painel Advanced #1C1C1C; bordas #2A2A2A; trilhos #303030.
- Âmbar #F2B53B (destaque); azul #2D5A94 e azul-escuro #193863; textos #F2F2F2, #DCDCDC, #A8A8A8, #858585.
- Satoshi Light, Regular, Medium e Bold (as mesmas do lusLAYERS).
- Marca: "lus" Light #DCDCDC + "VERB" Bold #F2B53B, 24 px.

## Janela e layout (px a 1000 × 520)

Redimensionável pelo canto, de 700 a 1700 de largura, sempre na mesma proporção: tudo escala junto,
como no lusLAYERS.

| Elemento | x | y | w | h | Observações |
|---|---|---|---|---|---|
| Marca | 26 | 20 | — | 32 | |
| Presets | 214 | 18 | 270 | 44 | ‹ nome › ; um ponto âmbar depois do nome quando o preset foi alterado |
| Mix | 552 | 18 | 122 | 44 | pílula "MIX  100%" |
| Out | 684 | 18 | 134 | 44 | pílula "OUT  0.0 dB" |
| A/B | 828 | 18 | 92 | 44 | dois círculos de 36; o ativo em âmbar com texto escuro |
| Bypass | 930 | 18 | 44 | 44 | aceso = ligado (fundo #2A2214, anel âmbar 55%, ícone âmbar) |
| Área visual | 0 | 68 | 1000 | 178 | de ponta a ponta |
| Painel Advanced | 22 | 64 | 956 | 186 | por cima da área visual, abre no "⋯" |
| Cartão dos controles | 22 | 255 | 956 | 216 | raio 18 |
| "DISTANCE" | +30 | +26 | — | — | 12 px, espaçamento 0,24 em, #DCDCDC |
| Type (segmentado) | +430 | +16 | ~340 | 36 | "TYPE" + Room, Chamber, Plate, Hall; o escolhido em âmbar com texto escuro |
| Valor da Distance | direita −30 | +12 | — | 40 | 34 px Light #F2F2F2 |
| Slider da Distance | +30 a −30 | +74 | 896 | 8 | gradiente âmbar → #B39A5E → #6E7C8E → #2D5A94 → #193863; régua de 11 marcas; botão branco de 28 com halo; NEAR / FAR embaixo |
| Decay | +30 | +140 | 262 | 56 | pílula |
| Tone | +302 | +140 | 262 | 56 | pílula, preenchimento a partir do centro, marca no centro |
| Pre-delay | +574 | +140 | 286 | 56 | pílula com o botão SYNC à direita |
| "⋯" | +870 | +140 | 56 | 56 | anel âmbar quando o Advanced está aberto |
| Botão de tamanho | 950 | 485 | 26 | 26 | duas setas na diagonal; abre Custom Size, Mini (700), Small (850), Medium (1000), Large (1300), Very Large (1600); os que não cabem na tela ficam apagados |
| Barra de ajuda | 62 | 482 | 876 | 32 | centralizada, 12 px #858585, no máximo 2 linhas |

(+x/+y = dentro do cartão dos controles.)

O Type foi para o topo do cartão porque os quatro controles não cabiam na linha de baixo. Ficou assim
no mockup aprovado.

Ajustes feitos no plugin (12/12): a pílula do Pre-delay tem o trilho 6 px mais curto, o valor em +169 e
o SYNC a 8 px da borda, para "200 ms" não encostar no botão; com o Advanced aberto, a área visual some
(sobrava um pedaço do "TAIL" na borda direita). Fotos do plugin em `plugin/`.

## Parâmetros

| Controle | Faixa | Padrão | Slider | Mostra |
|---|---|---|---|---|
| Distance | 0 a 100 | 35 | linear | "35" |
| Type | Room, Chamber, Plate, Hall | Chamber | — | — |
| Decay | 0,2 a 10 s | 1,5 s | logarítmico: s = 0,2 · 50^x | "320 ms" abaixo de 1 s; "1.50 s"; "10.0 s" |
| Tone | −100 a +100 | 0 | linear | "0", "Dark 35", "Bright 20" |
| Pre-delay | 0 a 200 ms | 10 ms | linear | "10 ms" |
| Sync | liga/desliga | desligado | — | ligado: o slider anda em 4 passos (1/64, 1/32, 1/16, 1/8; padrão 1/16) e mostra a nota |
| Mix | 0 a 100% | 100% | — | |
| Out | −12 a +12 dB | 0 dB | — | |
| De-ess | 0 a 12 dB, passos de 0,5 (0 = Off) | Off | linear | "−6.0 dB" / "Off" |
| Ducking | 0 a 100% | 0% | linear | |
| HP | Off, 20 a 500 Hz | Off | logarítmico, ponta esquerda = Off | |
| LP | 2 a 20 kHz, Off | Off | logarítmico, ponta direita = Off | |
| Motion | 0 a 100 | 0 | linear | |
| Width | 0 a 150% | 100% | linear | |
| Low Mono | liga/desliga (abaixo de 150 Hz) | desligado | botão | |
| Mono Check | liga/desliga, não vai no preset | desligado | botão | |

- A Distance não mexe no Pre-delay: são independentes.
- Sem Freeze na primeira versão. Sem compressão nem distorção.
- Duplo clique volta ao padrão; Shift = ajuste fino (como no lusLAYERS).
- Enquanto só o Chamber existir, os outros tipos aparecem apagados. Num release público, o seletor fica
  escondido até haver pelo menos dois tipos.

## Painel Advanced

Título "ADVANCED" em âmbar e, à direita, "reverb only · the dry voice is never touched". Três colunas
de duas linhas (rótulo, trilho, valor):

| Coluna 1 | Coluna 2 | Coluna 3 |
|---|---|---|
| DE-ESS | HP | MOTION |
| DUCKING | LP | WIDTH |

Embaixo, dois botões largos: LOW MONO e MONO CHECK. Ligado = borda âmbar 75%, fundo #3A2E17, texto
âmbar. Mono Check foi proposta do mockup, igual à do lusLAYERS.

## Área visual (direção B)

Tudo o que aparece é o que o áudio está fazendo: nada de enfeite.

- **Cabeçalho:** à esquerda a legenda (● VOICE branco, ● EARLY âmbar, ● TAIL na cor da cauda). À direita
  os medidores: "DECAY 1.50 S · PRE 10 MS", com "PRE 1/16 = 125 MS" quando o Sync está ligado, e
  "DUCK −4.1 DB" e "DE-ESS −6.0 DB" só quando esses controles estão acima de zero.
- **Régua do tempo em duas zonas:** os primeiros 30% da largura são a zona ampliada, de 0 até
  ts = máx(30 ms, pre-delay + duração das primeiras reflexões + 20 ms). O resto é linear até
  T = máx(1,6 · ts, (pre-delay + fim da cauda) · 1,05). Uma pequena quebra "//" na linha de base marca a
  troca de escala. As marcas de tempo são "redondas" em cada zona (20 ms, 50 ms, 500 ms, 1 s...).
  Testado de 0,2 a 10 s.
- **Escala vertical:** o topo é 0 dB (a voz); a linha de base é o nível de início da cauda menos 60 dB.
  Assim a curva encosta na base exatamente no Decay.
- **Voz:** uma barra branca em t = 0, com a altura do nível que entra, ao vivo.
- **Pre-delay:** o vão é sombreado (branco 2%), com a borda tracejada em âmbar e "PRE" escrito quando
  há espaço.
- **Primeiras reflexões:** hastes e pontos âmbar (tempo e nível de cada uma), que brilham quando a voz
  canta. O Plate não tem reflexões discretas.
- **Cauda:** a banda do médio preenchida, com gradiente da cor inicial (âmbar → azul conforme a Distance)
  até a cor final (Tone: Dark → azul-noite, Bright → creme). Por cima, a linha do grave (azul-escuro,
  "LOWS") e a do agudo (tracejada, "HIGHS"): o Tone aparece no agudo morrendo antes ou junto.
- **Ao vivo:** a opacidade da cauda acompanha o nível real da cauda; o Ducking abaixa a curva enquanto a
  voz canta; o Motion faz a curva ondular devagar. Na borda direita, um medidor fino com o nível da
  cauda ("TAIL").
- **Bypass:** a área escurece 55%.
- **Arrastar no desenho** (aprovado com a direção B): as alças aparecem só com o mouse em cima. O
  círculo no fim da cauda muda o Decay e mostra o valor. A borda do vão muda o Pre-delay (não com o Sync
  ligado). Arrastar em qualquer outro lugar para cima ou para baixo muda a Distance (para cima = longe).
  A régua fica parada durante o arraste.

### Dados que o motor entrega para a área visual

- Primeiras reflexões: tempo (ms), nível (dB em relação à entrada) e posição no estéreo de cada uma.
- Tempo de queda do grave, do médio e do agudo; nível de início da cauda; pre-delay efetivo (com o Sync,
  pelo andamento do projeto).
- Ao vivo, a ~30 quadros por segundo: nível da voz que entra, nível da cauda, quanto o Ducking e o
  De-ess estão abaixando.

## Textos da barra de ajuda

Em `mockup/common.js` (`HELP` e `VISUAL_HELP`). Texto padrão: o mesmo do lusLAYERS, "Hover a control to see what
it does · Drag to adjust · Shift = fine · Double-click = default · Drag the corner to resize" (o mockup
omitiu o "Shift = fine").
