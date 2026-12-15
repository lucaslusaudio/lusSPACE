# lusSPACE — instruções para o Claude

## Quem e como
- Lucas Lus, engenheiro de mixagem brasileiro, sem experiência em programação. Windows + Reaper.
  **Sempre em português do Brasil.**
- Respostas enxutas. Sem jargão de programação quando não for preciso; números medidos, não impressões.
- Precisão antes de economia: compilar o código real e medir. Nunca afirmar sobre o som sem medir.

## Jeito de trabalhar (o mesmo do lusRACK)
- O Lucas junta as mudanças numa lista ("Lista de próximas mudanças" no README) e dá o sinal; só
  então implementar, tudo de uma vez.
- Medir antes e depois de toda mudança de som e mostrar os números.
- Conversar antes de mudanças arriscadas. Análises externas: conferir no código e opinar, sem mexer
  em nada até ele pedir.
- Patch/commit só quando ele pedir.
- Lembrar o Lucas, sempre que ele falar de uma próxima alteração, dos itens marcados "LEMBRAR" no
  README (hoje: nenhum).

## O README é a memória do projeto
- `README.md` guarda as decisões, as referências, a divisão do trabalho, a "Lista de próximas
  mudanças" e (depois) o changelog. Ler antes de propor qualquer coisa; atualizar a cada decisão.
- Medições das referências: `refs/results/summary.md` (e `summary.json`).

## Divisão do trabalho
- Claude Code no Windows: motor, medições (`refkit/`), renders às cegas em `.wav`, VST3, Reaper, CPU,
  release.
- Conversa no app (nuvem, Linux): conceito, mockups de interface, segunda opinião.
- Lucas: ouvir e decidir. No teste às cegas, nomes neutros (A, B, C...), mesmo volume, ordem sorteada;
  o gabarito só depois da resposta dele.

## Kit de medição (`refkit/`, detalhes em `refkit/README.md`)
- Python com numpy, scipy, pedalboard, matplotlib (`pip install -r refkit/requirements.txt`).
  Rodar sempre com `python -I`.
- `make_signals.py` (sinais) → `render.py params|capture|render|import-suite` → `analyze.py --png`.
- Depois de qualquer mudança no kit: `selftest.py` precisa terminar em `ALL PASSED`.
- Renders em `refs/renders/` (fora do git). Resultados em `refs/results/` (vão para o git, para a
  conversa no app ler). Estados capturados em `refs/states/`, plano em `refs/plan.json`.
- `capture` abre a janela do plugin: precisa do Lucas na frente do computador. O resto é automático.
- Plugin que não abrir no pedalboard: suíte no Reaper (`import-suite`).
- Delay sempre em ms (sem andamento fora da DAW); Mix 100%.

## Projeto
- `Source/` (plugin), `Source/ui` (interface), `Source/dsp` (motor), `Source/Params.h` (faixas e textos),
  `tests/plugin_test.cpp` (precisa terminar em `ALL PASSED`), `tools/snapshot.cpp` (foto da interface).
- Compilar **fora** de `C:\Users\User\Desktop\lus` (o Reaper lê essa pasta inteira, inclusive builds):
  `cmake -S . -B <pasta> -A x64 -DLUS_BUILD_TOOLS=ON` e `cmake --build <pasta> --config Release`. O cmake
  está dentro do Visual Studio Build Tools 2022. Para não baixar o JUCE de novo:
  `-DFETCHCONTENT_SOURCE_DIR_JUCE=<lusRACK>/build/_deps/juce-src`.
- **Nunca** guardar imagem ou fonte em variável `static`: o plugin trava a DAW ao ser descarregado (o Reaper some da
  tela e o processo fica rodando). Antes de instalar, `lusverb_unload <plugin.vst3> 5` precisa terminar em `ok`.
- Instalar (só com o OK dele, Reaper fechado, pede administrador): `C:\Program Files\Steinberg\Lus Audio`.
  O Reaper que ele usa é o portátil `C:\Users\User\Desktop\CUSTOM REAPER`, que já lê essa pasta.
- JUCE 8 + CMake, C++20, VST3 (Windows x64), como os outros plugins da linha.
- Trocas de parâmetro sem estalo, latência fixa, render igual com qualquer buffer.
- Visual: base do lusLAYERS (`lusLAYERS/Source/ui/Theme.h`), barra de ajuda com no máximo 2 linhas.
- Interface do lusVERB: `docs/ui/lusVERB/SPEC_UI.md` (layout, parâmetros, área visual, textos) e o
  código do mockup em `docs/ui/lusVERB/mockup/`. Antes de mudar algo do layout aprovado, conversar.
- Commits terminam com as linhas de atribuição pedidas pelo ambiente.
