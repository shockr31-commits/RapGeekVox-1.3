# Rap Geek Vox - marco 1.3

Plugin VST3 de voz com 3 canais independentes (Main, Backing, Ad-Libs).
Cadeia por canal: Clean > EQ > Comp > De-Ess > Saturate > Doubler > Delay > Reverb > Limiter.
Mixer (volume, pan, mute, solo), presets prontos, RANDOM com historico, SALVAR, cadeados por modulo
e ANALISAR MINHA VOZ, botao ? com explicacao simples e janela grande de cada efeito (sugere EQ, passa-alta, de-esser, compressor e gate a partir da sua voz).

## Como compilar (GitHub)
1. Crie um repositorio no GitHub e envie TODOS os arquivos desta pasta (inclusive a pasta .github).
   Os arquivos CMakeLists.txt, Source, Assets e .github precisam ficar na raiz do repositorio.
2. Aba Actions > "Compilar Rap Geek Vox" > Run workflow.
3. Quando ficar verde, abra a execucao e baixe "RapGeekVox-VST3" em Artifacts.
4. Descompacte e copie a pasta "Rap Geek Vox.vst3" para C:\Program Files\Common Files\VST3
5. No FL Studio: Options > Manage plugins > Find installed plugins.
