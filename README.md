# lusSPACE

Série espacial da **Lucas Lus Audio**: reverb e delay algorítmicos (sem convolução), do mesmo
código, no esquema do lusRACK:

| Plugin | O que é | Estado |
|---|---|---|
| **lusVERB** | reverb | 0.2.0: Chamber pronto para o teste no Reaper |
| **lusECHO** | delay com textura | conceito |
| **lusSPACE** | os dois juntos, com roteamento delay → reverb, em série ou em paralelo | conceito |

## Decisões (conversa de 10/12/2026)

- **Sem convolução.** Todo o som sai de linhas de atraso, filtros e realimentação. Respostas de
  outros plugins servem só como régua de medição.
- **Ordem:** lusVERB com um tipo só até ficar perfeito → os outros tipos → lusECHO → lusSPACE.
- **Plugin criativo = direto e intuitivo.** Poucos controles, com uma macro que move várias coisas
  de uma vez (no espírito do Character do lusLAYERS; ideia em discussão: **Distance**, perto → longe,
  movendo relação primeiras reflexões/cauda, brilho e densidade). Ela não mexe no pré-delay.
- **Controles:**
  - Sem decaimento separado por banda. No lugar: um **Tone** (a cauda escurece/clareia ao cair).
  - Ficam: **De-ess** na entrada do reverb (reaproveitar o lusDS) e **Ducking**.
  - **Grave mono na cauda**: entra desligado; o Lucas testa e decide.
  - **Pré-delay** separado da Distance, com Sync que se desliga (nasce desligado).
  - **HP/LP, Width e Motion** (modulação) no Advanced. Freeze fora da primeira versão.
  - **Sem compressão nem distorção** dentro do reverb.
- **Reverb:** tipos Room, Chamber, Plate, Hall (Spring talvez depois). O Room precisa cobrir um
  ambiente bem curto (abaixo de 0,9 s); referência: **ValhallaRoom**, Dark Room e Chamber.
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

- Presets não mexem em Mix, Out, Bypass nem Mono Check (dependem da sessão). Os de fábrica são
  provisórios e só aparecem os de tipos com motor. Os do usuário ficam em Documentos/Lucas Lus
  Audio/lusVERB. Bypass e Mono Check são comuns ao A e ao B.

- **Botão de tamanho** (pedido do Lucas, 0.1.1), ao lado do canto de redimensionar: Custom Size (o
  último tamanho arrastado), Mini 70%, Small 85%, Medium 100%, Large 130% e Very Large 160%. Sem o
  submenu "Scaling" do print de referência: aqui a interface inteira já escala junto.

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

Revisto em 12/12/2026: a busca sonora passou para o Claude Code, porque os áudios das referências
(8 GB, fora do git), o VST3 e o Reaper estão no Windows.

- **Conversa no Claude (app):** conceito, mockups de interface e segunda opinião (ler o código e as
  medições e criticar).
- **Claude Code no Windows:** motor, medições com o kit (`refkit/`), renders às cegas contra as
  referências, VST3, instalação no Reaper, CPU, releases.
- **Lucas:** ouvir e decidir.
- **Este README é a memória comum.** Toda decisão entra aqui; as medições ficam em `refs/results/`.

## Kit de medição das referências

`refkit/` (ver `refkit/README.md`): gera os sinais de teste, renderiza os plugins de referência sem
DAW (pedalboard), com varredura automática de parâmetros, e mede tudo:
- no reverb: RT60/EDT por oitava, pré-delay, densidade de ecos, cor, ressonâncias metálicas,
  modulação, estéreo, distorção e ruído;
- no delay: tempos, feedback, filtro e harmônicos por repetição, compressão, wow/flutter e ruído.

Conferido com respostas conhecidas (`refkit/selftest.py`, ALL PASSED em 10/12).

## Próximos passos

1. ~~Medir as referências~~ (feito em 11/12: matriz + 37 presets LUS, em `refs/results/`).
2. ~~Mockup da interface do lusVERB~~ (aprovado em 12/12: `docs/ui/lusVERB/SPEC_UI.md`).
3. ~~Projeto JUCE e interface do lusVERB~~ (12/12, 0.1.1 instalada no Reaper do Lucas). O som passa limpo e a
   área visual usa o modelo do mockup, movido pelo nível real da entrada. Fotos: `docs/ui/lusVERB/plugin/`.
4. ~~Motor do Chamber~~ (12/12, **0.2.0**): três rodadas às cegas contra o Capitol e o VintageVerb. Na voz, o
   lusVERB ficou em 1º; na caixa, o impacto vem com a Distance em 15 a 20. História e números na seção 5 de
   `docs/lusVERB-SPEC.md`; som em `Source/dsp/ReverbEngine.h`.
5. ~~Chamber no Reaper~~: o Lucas testou a 0.2.0 no Reaper e **aprovou** ("gostei muito", 15/12).
6. Próximo, a confirmar com o Lucas: Room, depois Plate, Hall e os presets de fábrica.

## Reaper fechado, mas com o processo rodando (achado em 12/12)

Causa: plugins nossos. A textura de granulado do fundo ficava numa variável permanente, presa à placa de vídeo, e só era
solta quando o Reaper descarregava o plugin; nessa hora o driver da AMD trava o processo. Teste:
`tools/unload_test.cpp`. Testados os instalados: travam
o **lusRACK e os seis individuais** (0.24.0: `LusLookAndFeel.cpp`, `static const juce::Image tile`) e o lusVERB 0.1.x.
Passam: lusVERB 0.2.0, lusEQ, lusLENS e lusLAYERS 0.2.0 (mas o código atual do lusLAYERS, v0.5, tem a mesma linha em
`Theme.h`). lusVOCALREC: o teste não deu resposta. Corrigido no lusRACK 0.24.1
(instalada em 12/12, com os seis individuais). Falta no lusLAYERS.

## Lista de próximas mudanças

(vazia)
