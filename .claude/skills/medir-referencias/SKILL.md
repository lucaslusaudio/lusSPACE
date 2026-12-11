---
name: medir-referencias
description: Renderiza e mede os reverbs e delays de referência do Lucas (VintageVerb, H-Delay, EchoBoy...) com o kit refkit, e envia os resultados para o git. Use quando o Lucas pedir para medir referências, capturar presets ou rodar a matriz.
argument-hint: "[nome ou regex de uma entrada do plano, ou vazio = tudo]"
---

# Medir as referências

Responda em português, curto: o que foi renderizado, o que falhou e onde estão os resultados.
Não mexa no código do kit sem o Lucas pedir.

1. Preparar (uma vez por máquina): `python -m pip install -r refkit/requirements.txt`,
   `python -I refkit/make_signals.py` e `python -I refkit/selftest.py` (precisa dar `ALL PASSED`;
   se não der, pare e mostre).
2. Localizar os plugins: procurar os `.vst3` em `C:\Program Files\Common Files\VST3` (e subpastas).
   Para Waves, achar o `WaveShell*-VST3*.vst3` e listar os nomes de dentro com
   `python -I refkit/render.py params --plugin "<WaveShell>"`.
3. Parâmetros: rodar `render.py params` em cada plugin e montar/atualizar `refs/plan.json` a partir de
   `refkit/plan.example.json`, com os nomes reais. Seguir a matriz de `refkit/README.md`.
   Delay sempre em ms; Mix 100%.
4. Presets do Lucas: `render.py capture` abre a janela do plugin. Avise o Lucas antes, uma por vez:
   "escolha o preset X e feche a janela". Salvar em `refs/states/<nome>.state`.
5. Renderizar: `python -I refkit/render.py render --plan refs/plan.json` (ou `--only "$ARGUMENTS"`).
   - Plugin que não carregar: anotar e propor ao Lucas o plano B (suíte no Reaper, `import-suite`).
   - Se aparecer NaN/Inf ou pico acima de 0 dBFS, anotar no resumo.
6. Medir: `python -I refkit/analyze.py --png`. Conferir `refs/results/summary.md`.
7. Enviar: commit só de `refs/results/`, `refs/plan.json` e `refs/states/` (nada de `.wav`), com a
   mensagem `refs: medições <data>`. Pedir confirmação ao Lucas antes do push.
