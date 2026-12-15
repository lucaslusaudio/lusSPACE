# lusVERB: especificação (rascunho 0.5, 12/12/2026)

Reverb algorítmico da série lusSPACE. Este rascunho cobre o **primeiro tipo, o Chamber**; os outros
tipos só começam quando ele estiver perfeito.

Legenda: **[decidido]** está no README; **[proposta]** saiu das medições e espera o ok do Lucas;
**[aberto]** falta decidir.

## 1. Ideia

- [decidido] Reverb criativo, direto e intuitivo: poucos controles e uma macro que move várias coisas.
- [decidido] Sem convolução. Tipos: Room, Chamber, Plate, Hall.
- [proposta] Começar pelo **Chamber**: é o tipo de 9 dos 21 presets LUS de reverb (Hall 4, Plate 2,
  Room 2, outros 4).
- [decidido] Mora em aux: nasce com Mix 100%. Também funciona em insert.

## 2. O que os 21 presets LUS dizem

| Medida | Faixa | Mediana | Consequência |
|---|---|---|---|
| RT60 | 0,9 a 2,9 s | 1,5 s | Decay nasce em 1,5 s |
| 8 kHz contra 1 kHz | −17 a −1,5 dB | −9 dB | Tone no centro já é escuro |
| 125 Hz até −5 dB ou menos | 6 de 21 | – | HP no retorno entra |
| Estáticos (sem modulação) | 14 de 21 | – | Motion nasce em 0; liso mesmo parado |
| Correlação L/R da cauda | −0,05 a 0,13 | ~0 | nasce aberto; Width é secundário |

## 3. Alvos do Chamber [proposta]

Faixas dos 9 presets Chamber (6 Capitol, 2 VintageVerb, 1 MannyM). O alvo é o ponto de partida
(Distance e Tone no padrão).

| Medida (kit) | Referências | Mediana | Alvo |
|---|---|---|---|
| RT60 | 0,9 a 2,2 s | 1,4 s | o valor do botão, ±5% |
| grave× (125 Hz) | 0,87 a 1,29 | 1,0 | 0,9 a 1,1 |
| agudo× (4 kHz) | 0,75 a 1,01 | 0,83 | 0,75 a 0,9 |
| do primeiro som ao pico | 5 a 66 ms | 12 ms | 8 a 15 ms |
| C80 | −2,2 a +5,2 dB | +2,3 dB | +1 a +4 dB |
| vira cauda contínua (`dense_ms`) | 15 a 42 ms no Capitol; até 292 nos outros | 39 ms | até 40 ms |
| densidade da cauda | 0,86 a 1,02 | 1,01 | 0,97 ou mais |
| cor 4 kHz / 8 kHz | +0,1 a −9,5 / −1,5 a −17 dB | −3,5 / −8,6 dB | −4 / −9 dB (±1,5) |
| cor 8 kHz só na cauda | −8 a −26 dB | −12 dB | uns 3 dB abaixo do total |
| correlação da cauda | −0,05 a 0,12 | 0,01 | dentro de ±0,1 |
| ressonância | 1,3 a 8,2 dB* | 3,8 dB | até 2 dB, medida acima de 400 Hz |
| variação com Motion 0 | −97 dB (Capitol) | – | −90 dB ou menos |
| distorção (`n-lin`) | −107 dB ou menos (Capitol) | – | −90 dB ou menos |

\* Conferido em 12/12: está inflado. Ruído puro com a cor e a queda dos Capitol, sem ressonância nenhuma,
já marca 1,1 a 2,4 dB a partir de 200 Hz. Acima de 400 Hz os Capitol ficam entre −0,3 e +2,1 dB: o alvo de
2 dB vale. Sobre o `n-lin`: com a cor do lusVERB o medidor para em torno de −90 dB mesmo numa convolução
perfeita; a distorção real foi medida contra a resposta ao impulso do próprio motor.

## 3b. Ambiente curto (tipo Room): alvos [proposta]

Medido no ValhallaRoom (Dark Room, Dark Chamber, Large Chamber) com Decay 0,3 / 0,5 / 0,8 s, Pre-delay
0 e o resto no padrão (renders `curto_` em `refs/results/summary.md`).

| Medida | ValhallaRoom | VintageVerb Room/Chamber, mesmos tempos | Alvo |
|---|---|---|---|
| RT60 contra o botão | −14 a 0% | +19 a +83% | ±5% |
| EDT (tamanho percebido) | 0,14 a 0,78 s | 0,93 a 1,61 s | até 1,1× o RT60 |
| pico da energia | 4 a 17 ms | 66 a 124 ms | até 15 ms |
| C80 com Decay 0,5 s | +10 a +15 dB | −5 a −1 dB | +10 dB ou mais |
| grave× / agudo× | 0,95 a 1,09 / 0,88 a 1,02 | 0,89 a 1,20 / 0,78 a 0,99 | 0,95 a 1,05 / 0,9 a 1,0 |
| cor 8 kHz | −3 a −4 dB | −7 a −8 dB | −4 dB (mais escuro no Tone) |
| L vazando para R (impulso só no L) | −10 a −22 dB | −5 a −0,5 dB | −12 dB ou menos |

Consequências para o motor, já no Chamber:
- **Com Decay curto o reverb precisa encolher junto.** O VintageVerb em 0,3 s ainda soa com cerca de
  1 s ou mais (EDT), porque o ataque dele não encolhe. Difusor e primeiras reflexões acompanham o Decay.
- **A Distance não pode alongar o ambiente curto:** em Far, o pico fica limitado a 10% do Decay.
- O Room preserva o lado da fonte (o que entra na esquerda soa na esquerda).
- "Dark" aí é pouco agudo acima de 8 kHz (High Cut de fábrica); em 8 kHz ele é mais claro que os
  presets LUS.

## 4. Controles

Textos da interface em inglês, como no lusLAYERS. Faixas e padrões aprovados com a interface em 12/12
(`docs/ui/lusVERB/SPEC_UI.md`, que vale em caso de diferença).

| Controle | Onde | Faixa | Padrão | Situação |
|---|---|---|---|---|
| Distance | principal, grande | 0 a 100 (Near → Far) | 35 | macro [aberto] |
| Type | principal | Room, Chamber, Plate, Hall | Chamber | [decidido] |
| Decay | principal | 0,2 a 10 s | 1,5 s | [decidido] |
| Tone | principal | −100 a +100 (Dark → Bright) | 0 | [decidido] |
| Pre-delay | principal | 0 a 200 ms, ou nota (1/64 a 1/8) com Sync ligado | 10 ms, Sync desligado | [decidido] ter Sync que se desliga; faixas [decidido] |
| De-ess | Advanced | Off a 12 dB | Off | [decidido] |
| Ducking | Advanced | 0 a 100% | 0 | [decidido] |
| Low Mono | Advanced, liga/desliga | – | desligado | [decidido], o Lucas testa |
| HP / LP | Advanced | 20 a 500 Hz / 2 a 20 kHz | Off / Off | [decidido] |
| Motion (modulação) | Advanced | 0 a 100 | 0 | [decidido] |
| Width | Advanced | 0 a 150% | 100% | [decidido] |
| Mono Check | Advanced, liga/desliga; não é salvo | – | desligado | [decidido] |
| Freeze | – | – | – | [decidido] fora da primeira versão |
| Mix, Out, A/B, presets, Bypass | topo | como no lusLAYERS | Mix 100%, Out 0 dB (±12) | [decidido] |

Nível: trocar Decay, Distance, Tone ou Type não muda o volume percebido em mais de 1 dB.

### O que a Distance move [proposta]

| | Near (0) | Padrão (35) | Far (100) |
|---|---|---|---|
| C80 (primeiras reflexões contra a cauda) | +8 dB | +3 dB | −6 dB |
| pico da energia | 5 ms | 12 ms | 60 ms |
| 8 kHz | +2 dB | 0 | −4 dB |
| densidade no começo | reflexões separadas | densa em 40 ms | já difusa |

[decidido] Ela **não** mexe no pré-delay: o tempo que o Lucas ajusta não foge do lugar.

## 5. Motor [proposta, a validar no protótipo]

1. Pré-delay → De-ess (lusDS, sem latência).
2. **Primeiras reflexões:** 12 a 20 por lado, com posições fixas por tipo; a Distance muda o nível, o
   espaçamento e o brilho.
3. **Difusor:** 4 estágios de 8 canais (atrasos curtos + mistura), para a cauda ficar contínua em
   até 40 ms.
4. **Cauda:** rede de 16 linhas de atraso com realimentação, tempos de 20 a 90 ms sem múltiplos em
   comum. Cada linha tem um filtro de absorção, que faz o Decay e o Tone.
5. **Motion:** modulação lenta das linhas; em 0, parada de verdade.
6. Low Mono → Ducking → HP/LP → Width → Mix/Out.

Regras: latência zero, sem estalos ao mexer ou trocar de tipo, render idêntico com qualquer buffer,
44,1 a 192 kHz soando igual. Meta de CPU: definir depois de medir o protótipo.

### Protótipo 1 (12/12): `Source/dsp/ReverbEngine.h`, render em `tools/render.cpp`

Mudanças em relação à proposta: **32 linhas** em vez de 16 (37 a 113 ms, cauda mais lisa; o motor todo gasta
0,8% de um núcleo, 2% com Motion); os tempos encolhem com o Decay; mudança de tempo é sempre troca com
fade, nunca deslize. O alcance da Distance está na tabela `Tuning`.
**[decidido em 12/12] O Lucas ouviu e aprovou o alcance da Distance** (voz e caixa do kit, 0/35/70/100).

| Medida (Distance 35, Decay 1,5 s) | Alvo | Protótipo 1 |
|---|---|---|
| RT60 no médio (500 Hz e 1 kHz) | 1,5 s ±5% | 1,48 s |
| grave× / agudo× | 0,9 a 1,1 / 0,75 a 0,9 | 1,00 / 0,85 |
| do primeiro som ao pico | 8 a 15 ms | 12 ms |
| C80 | +1 a +4 dB | +3,0 dB |
| vira cauda contínua / densidade | até 40 ms / 0,97 ou mais | 15 ms / 1,00 |
| cor 4 kHz / 8 kHz | −4 / −9 dB (±1,5) | −2,9 / −9,1 dB |
| cor 8 kHz só na cauda | uns 3 dB abaixo do total | 3,3 dB abaixo |
| correlação da cauda | ±0,1 | −0,02 |
| ressonância acima de 400 Hz | até 2 dB | 0,4 dB |
| variação com Motion 0 | −90 dB ou menos | nenhuma |
| distorção real | −90 dB ou menos | −136 dB |

Em Far o C80 chega a −3,8 dB (a proposta era −6): aprovado assim.

### Teste às cegas 1 (12/12) e protótipo 2

| Teste | Preferido do Lucas | lusVERB (protótipo 1) |
|---|---|---|
| 1. voz com a seca | Capitol, com o VintageVerb perto | 3º |
| 2. caixa com a seca | **lusVERB** | 1º |
| 3. voz só reverb | lusVERB e VintageVerb próximos, mas o ataque do lusVERB soou estranho: "soquinhos duplicados" | empate, com defeito |
| 4. caixa só reverb | **lusVERB** | 1º |
| 5. voz, preset de voz (contra o Capitol) | **lusVERB** | 1º |
| 6. caixa, preset de bateria (contra o Capitol) | **lusVERB** | 1º |

O defeito foi achado na medição: 47% da energia chegava em 20 ms e quase nada entre 20 e 50 ms; o nível caía e
voltava 8,3 dB aos 38 ms (nos seis Capitol, 0,8 a 2,9 dB). **Protótipo 2:** a cauda passou a ser ouvida em pontos
espalhados das 32 linhas, e não só no fim delas; a queda e volta ficou em 0,9 dB no padrão e no máximo 1,8 dB
em toda a Distance. **Alvo novo, para todos os tipos: até 3 dB de queda e volta nos primeiros 200 ms**
(janela de 20 ms, 200 Hz a 4 kHz).

### Teste às cegas 2 (12/12) e protótipo 3

Voz, só reverb e com a seca: **lusVERB (protótipo 2) em 1º nos dois**, contra Capitol e VintageVerb. Caixa:
o Lucas preferiu o protótipo 1 ao 2 nas duas vezes. Motivo medido: com o mesmo volume, o pico do reverb na
caixa caiu de −10,1 para −13,3 dB.

### Teste às cegas 3 (12/12) e decisão

O protótipo 3 tentava juntar os dois (começo mais pesado, sem buraco) e **perdeu nos quatro**: na voz para o 2
("algo estranho no ataque da última vogal") e na caixa para o 1. Descartado.

O que separa os motores é a velocidade com que uma nota enche o reverb (média de 60 alturas, Distance 35):

| | Capitol | VintageVerb Chamber | 1 | 2 | 3 |
|---|---|---|---|---|---|
| tempo para a nota encher | 54 a 88 ms | 129 ms | 20 ms | 51 ms | 33 ms |

Voz pede entrada lenta, caixa pede entrada rápida: é a própria Distance. Com Distance entre 15 e 20 o motor 2
chega ao pico do motor 1 na caixa (−9,5 dB em 20, contra −10,1), sem o buraco.

**[decidido pelas escutas] O motor do Chamber é o protótipo 2.** Na caixa, Distance perto de 15 a 20; isso ainda é
medida, não escuta: falta o Lucas confirmar no Reaper, com material dele.

Protótipo 2 no padrão: RT60 1,55 / 1,49 s em 500 Hz / 1 kHz; grave× 1,01, agudo× 0,82; pico em 13,6 ms;
C80 +2,1 dB; contínua em 37 ms; cor −3,1 / −9,6 dB; ressonância 0,3 dB; distorção −136 dB.
C80 da Distance: +8,1 (0), +2,1 (35), −0,2 (70), −4,0 (100). Queda e volta: até 1,8 dB. Medições em
`refs/results/lusverb/`.

No plugin (0.2.0): som idêntico ao do motor medido; CPU em 48 kHz de 0,9% de um núcleo (2,0% com Motion), em
96 kHz 1,6% (3,9%). Quando o transporte começa num render, o reverb recomeça do zero: renders sempre iguais.

## 6. Teste de aceitação do Chamber

1. `refkit`: todos os alvos da seção 3, com os mesmos sinais das referências.
2. Conferir em 44,1/48/96 kHz, buffers de 64 a 1024 e silêncio (sem chiado nem NaN).
3. Renders às cegas contra o Capitol e o VintageVerb Chamber, com voz e caixa, no mesmo nível.
   Quem decide é o ouvido do Lucas.

## 7. Decisões de 11/12

1. A Distance **não** mexe no pré-delay.
2. Pré-delay com **Sync**, que se desliga (nasce desligado).
3. HP/LP, Width e Motion no Advanced; Freeze fora da primeira versão.
4. **Ambiente bem curto (abaixo de 0,9 s) faz falta:** entra no tipo Room. O Decay desce até 0,2 s em
   todos os tipos. Referência do Lucas: **ValhallaRoom**, modos **Dark Room** e Chamber (seção 3b).
5. **Sem compressão nem distorção** dentro do reverb.

## 8. Ainda em aberto

**Chamber aprovado pelo Lucas no Reaper em 15/12 (0.2.0).**

1. Faixas e padrões marcados como [proposta].

## 9. Como o motor entra no plugin

Feito na 0.2.0. `Source/dsp/ReverbEngine.h` é o som; `Source/dsp/VerbEngine.h` liga o som ao plugin e à área
visual. Como foi combinado:

- **Sem JUCE**, só C++20: o motor roda sozinho em `tools/render.cpp` (render e medição sem DAW).
- `lus::Settings` traz todos os controles; o pre-delay chega resolvido em ms (Sync incluído).
- `describe (Settings)` calcula o desenho com os mesmos números do áudio: reflexões, tempos de queda e nível da
  cauda. `Live` leva os valores ao vivo: voz, cauda, Ducking e De-ess.
- Os tipos sem motor soam como o Chamber (só chegam por automação; na interface estão apagados).
