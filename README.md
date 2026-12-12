# lusSPACE

Série espacial da **Lucas Lus Audio**: reverb e delay algorítmicos (sem convolução), do mesmo
código, no esquema do lusRACK:

| Plugin | O que é | Estado |
|---|---|---|
| **lusVERB** | reverb | conceito |
| **lusECHO** | delay com textura | conceito |
| **lusSPACE** | os dois juntos, com roteamento delay → reverb, em série ou em paralelo | conceito |

## Decisões (conversa de 10/12/2026)

- **Sem convolução.** Todo o som sai de linhas de atraso, filtros e realimentação. Respostas de
  outros plugins servem só como régua de medição.
- **Ordem:** lusVERB com um tipo só até ficar perfeito → os outros tipos → lusECHO → lusSPACE.
- **Plugin criativo = direto e intuitivo.** Poucos controles, com uma macro que move várias coisas
  de uma vez (no espírito do Character do lusLAYERS; ideia em discussão: **Distance**, perto → longe,
  movendo pré-delay, relação primeiras reflexões/cauda, brilho e densidade).
- **Controles:**
  - Sem decaimento separado por banda. No lugar: um **Tone** (a cauda escurece/clareia ao cair).
  - Ficam: **De-ess** na entrada do reverb (reaproveitar o lusDS) e **Ducking**.
  - **Grave mono na cauda**: entra desligado; o Lucas testa e decide.
  - Em discussão: pré-delay sincronizado, HP/LP no retorno, Width, Freeze.
- **Reverb:** tipos Room, Chamber, Plate, Hall (Spring talvez depois).
- **Delay:** Digital (limpo), Tape (usando o núcleo do Tape do lusSAT na realimentação, com wow e
  flutter) e Analógico (BBD); ping-pong e difusão (o eco vai virando reverb). O Lucas prefere
  delay com textura.
- **Visual:** base do **lusLAYERS** (plugin criativo), com o que couber dos outros:
  - grafite com granulado leve, fonte Satoshi, âmbar `#F2B53B`, azul `#2D5A94` / `#193863`;
  - janela compacta e redimensionável, barra de ajuda embaixo;
  - marca: "lus" fino em cinza claro + nome em dourado, caixa alta e negrito (como lusEQ/lusRACK);
  - nada de interface "preguiçosa": cauda e ecos desenhados ao vivo, mapa das primeiras reflexões,
    ecos numa linha do tempo.
  - Cores e fontes de referência: `lusLAYERS/Source/ui/Theme.h`.

## Interface do lusVERB (12/12/2026)

- Direção escolhida: **B · Linha do tempo** (voz, vão do pre-delay, primeiras reflexões e cauda caindo,
  com régua em duas zonas, que funciona de 0,2 a 10 s). Arrastar no desenho: fim da cauda = Decay,
  borda do vão = Pre-delay, vertical = Distance.
- Rótulos em maiúsculas espaçadas, como no lusLAYERS.
- Distance e Pre-delay são independentes; Pre-delay tem Sync (1/64 a 1/8). Advanced: De-ess, Ducking,
  HP, LP, Motion, Width, Low Mono e Mono Check. Sem Freeze, sem compressão, sem distorção. O Room vai
  até 0,2 s.
- Especificação completa, fotos e código do mockup: `docs/ui/lusVERB/` (`SPEC_UI.md`).

## Referências do Lucas

- **Reverb:** Valhalla **VintageVerb** (principal: versátil, som moderno; a interface é que ele acha
  "preguiçosa"). Também: UAD Capitol Chambers, Waves Rverb, Waves MannyM Reverb.
- **Delay:** Waves **H-Delay** (textura) e **Valhalla Delay** (limpo). Também: Soundtoys EchoBoy,
  Waves MannyM Delay.
- **Presets LUS** (11/12/2026): 37 presets do Lucas, com a maioria das sonoridades que ele busca
  (VintageVerb, RVerb, Capitol, MannyM Reverb/Delay, H-Delay, Valhalla Delay). Estados em
  `refs/states/`, medições com o prefixo `lus_` em `refs/results/summary.md`.
- **EchoBoy:** fora por enquanto.

## Como o trabalho se divide

- **Conversa no Claude (app):** conceito, especificação, protótipo do motor, análise das medições e
  renders às cegas em `.wav`. É onde acontece a busca sonora.
- **Claude Code no Windows:** renders das referências com o kit (`refkit/`), compilar o VST3, instalar
  no Reaper, CPU real, releases.
- **Este README é a memória comum.** Toda decisão entra aqui; as medições ficam em `refs/results/`.

## Kit de medição das referências

`refkit/` (ver `refkit/README.md`): gera os sinais de teste, renderiza os plugins de referência sem
DAW (pedalboard), com varredura automática de parâmetros, e mede tudo:
- no reverb: RT60/EDT por oitava, pré-delay, densidade de ecos, cor, ressonâncias metálicas,
  modulação, estéreo, distorção e ruído;
- no delay: tempos, feedback, filtro e harmônicos por repetição, compressão, wow/flutter e ruído.

Conferido com respostas conhecidas (`refkit/selftest.py`, ALL PASSED em 10/12).

## Próximos passos

1. ~~Medir as referências~~ (feito em 11/12: `refs/results/`).
2. Claude Code no Windows: criar o projeto JUCE do lusVERB e a interface completa seguindo
   `docs/ui/lusVERB/SPEC_UI.md`, com os parâmetros reais. Até o motor do Chamber ficar pronto, o som
   passa limpo e a área visual é alimentada por um motor provisório (o modelo do mockup).
3. Conversa: motor do Chamber, com renders às cegas comparados com as referências.

## Lista de próximas mudanças

(vazia)
