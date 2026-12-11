# Kit de medição das referências (lusSPACE)

Mede reverbs e delays que o Lucas usa como referência (VintageVerb, Rverb, Capitol, MannyM,
H-Delay, EchoBoy, Valhalla Delay...) com números, para guiar o som do lusVERB e do lusECHO.
**As respostas das referências servem só como régua: nada aqui é usado para convolução.**

Tudo roda sem DAW, direto nos `.vst3` instalados, pelo [pedalboard](https://github.com/spotify/pedalboard).
Plugin que não abrir assim (alguns Waves/UAD) vai pelo Reaper, com a "suíte" (ver abaixo).

## Instalar (Windows, uma vez)

    python -m pip install -r refkit/requirements.txt

## Passo a passo

1. **Sinais de teste** (48 kHz; sempre iguais, a partir de uma semente fixa):
   `python -I refkit/make_signals.py` → `refkit/signals/` (não vai para o git).
2. **Parâmetros de um plugin** (nomes para usar no plano):
   `python -I refkit/render.py params --plugin "C:/.../ValhallaVintageVerb.vst3"`.
   No WaveShell dos Waves, o comando lista os plugins de dentro; depois use `--shell "H-Delay Stereo"`.
3. **Capturar um preset** (precisa do Lucas): abre a janela do próprio plugin; ele escolhe o preset
   ou ajusta, fecha a janela, e o estado fica salvo.
   `python -I refkit/render.py capture --plugin "..." --state refs/states/vvv_meu_vocal.state`
   Também dá para usar um `.vstpreset` (`"preset": "..."` no plano).
4. **Plano**: copiar `refkit/plan.example.json` para `refs/plan.json` e montar. Cada entrada usa um
   estado salvo e/ou parâmetros, e pode ter `sweep` (todas as combinações dos valores listados).
   Valor `"raw:0.5"` ajusta o parâmetro pela posição normalizada (0 a 1).
5. **Renderizar**: `python -I refkit/render.py render --plan refs/plan.json` → `refs/renders/<nome>/`
   (um `.wav` por sinal e `meta.json` com o plugin, a versão e o valor final de todos os parâmetros).
6. **Medir**: `python -I refkit/analyze.py --png` → `metrics.json` e `plot.png` em cada render, e
   `summary.md` / `summary.json` em `refs/results/` (essa pasta vai para o git, para as medições
   chegarem a qualquer conversa).
7. Antes de confiar nos números depois de mexer no kit: `python -I refkit/selftest.py` (precisa
   terminar em `ALL PASSED`).

Cuidados:
- Renderizar com **Mix 100% (só o efeito)**. Se o seco vier junto, a análise percebe e o remove do
  impulso, mas anota no resultado.
- **Delay em ms, não sincronizado**: fora da DAW não existe andamento.
- Espaço em disco: ~45 MB por ajuste de reverb e ~35 MB por ajuste de delay.

## Plano B: suíte no Reaper

`make_signals.py` também gera `signals/suite_reverb.wav` e `signals/suite_delay.wav` (todos os
sinais em sequência). Numa trilha só com o plugin (Mix 100%), renderizar a trilha a 48 kHz, estéreo,
do começo ao fim do item, e depois:

    python -I refkit/render.py import-suite --file render.wav --kind reverb --name capitol_chamber1

## O que cada número quer dizer

Reverb (impulso, par de impulsos, sweep, silêncio):

| coluna | o que é |
|---|---|
| pre ms | pré-delay: do impulso até o primeiro som do reverb (−20 dB do pico) |
| pico ms | quando a energia chega ao máximo (o "bloom" do ataque) |
| RT60 s / EDT s | tempo para cair 60 dB (cauda) / queda inicial ×6 (o tamanho que se percebe) |
| grave× / agudo× | RT60 em 125 Hz e em 4 kHz dividido pelo do médio (1 = igual; >1 = dura mais) |
| C80 | energia dos primeiros 80 ms contra o resto, em dB (positivo = mais perto/definido) |
| denso ms / dens. | quando os ecos viram um chiado contínuo; densidade da cauda (1 = lisa, <0,9 = granulada) |
| cor 125 / cor 8k | equilíbrio tonal do reverb em dB, com 1 kHz = 0 (`color_late_db` no json: só a cauda) |
| resson. | quanto picos fixos sobressaem na cauda, em dB acima de um ruído ideal (0 = liso; >3 começa a soar metálico). As frequências ficam em `resonance_peaks` |
| corr / S/M | correlação L/R da cauda (0 = aberta, 1 = mono, negativa = fase invertida); lados contra meio em dB |
| variação / descorr. ms | modulação: o mesmo impulso duas vezes no mesmo render. −80 dB ou menos = estático; perto de 0 a +3 = respostas totalmente diferentes. Descorr. = quando as duas caudas deixam de se parecer. Por banda em `tv_bands_db` |
| n-lin | distorção + variação no tempo vistas pelo sweep (dB; abaixo de −70 = limpo) |
| ruído | ruído de fundo no silêncio em dBFS (– = nenhum) |

Delay (impulso, impulso só no L, par de impulsos, degraus de nível, sweep, silêncio):

| coluna | o que é |
|---|---|
| 1º ms / interv. | tempo da 1ª repetição / intervalo entre repetições |
| nível / dB/rep | 1ª repetição em dB contra a entrada / quanto cai por repetição (o feedback) |
| reps | repetições até 60 dB abaixo da primeira |
| pp | ping-pong (impulso só no L alternando de lado) |
| compr. | ganho da 1ª repetição com entrada a −6 dBFS menos com −30 dBFS (negativo = satura/comprime) |
| H2 −6 / H3 −6 | harmônicos da 1ª repetição com entrada a −6 dBFS RMS |
| flutter ¢ / deriva ¢ | variação rápida de afinação dentro de uma repetição (resolução ~1 cent) / afinação da 4ª menos a da 1ª (wow) |
| variação, n-lin, ruído | como no reverb |

Por repetição (`echoes` no metrics.json): tempo, nível, L/R, largura e cortes de grave/agudo
(−3 dB; vazio = sem corte na faixa medida).

## Precisão (conferida pelo selftest com respostas conhecidas)

RT60 por oitava ±5%, pré-delay ±0,5 ms, tempo de eco ±0,1 ms, feedback ±0,1 dB, cor ±2 dB em
125 Hz e ±1,5 dB acima, flutter ~1 cent. Um modo ressonante que começa 37 dB abaixo da cauda
(e dura o dobro) já aparece como +6,6 dB de ressonância, na frequência exata.

## Matriz sugerida

- **VintageVerb** (referência principal): todos os modos × as três cores (1970s, 1980s, Now), com
  Decay fixo (2 s), PreDelay 0, Mix 100%, o resto no padrão. Depois, nos modos favoritos do Lucas:
  Decay 1/2/4 s, tamanho e modulação em 3 posições cada.
- **Rverb, Capitol Chambers, MannyM Reverb**: os presets que o Lucas usa (captura).
- **H-Delay, EchoBoy, Valhalla Delay**: 300 ms, Mix 100%, feedback 0/50/80%, todos os modos/estilos;
  drive/saturação em 3 posições com feedback 0; e os presets do Lucas.
