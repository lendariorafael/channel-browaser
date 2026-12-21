# Channel Browser

Base VST3 Instrument para Windows x64, desenvolvida em C++ com JUCE.

## Etapa 1

A interface inicial usa uma paleta escura em azul-marinho. O instrumento recebe MIDI e produz um tom de teste de volume baixo para confirmar o funcionamento no host. O tom é temporário.

A deteção de instrumentos, o mini-host e as capturas reais serão implementados em etapas posteriores, mediante autorização.

## Compilação na nuvem

O GitHub Actions compila o VST3 em Windows x64 após cada alteração na branch main. Na execução de **Build Channel Browser**, descarregue o artefacto **Channel-Browser-Windows-x64**.

Extraia o ZIP, feche o FL Studio e copie a pasta completa **Channel Browser.vst3** para `C:\Program Files\Common Files\VST3`. Abra o FL Studio e atualize a lista de plugins.

Não é necessário instalar ferramentas de compilação no computador local. O JUCE é obtido durante a compilação na nuvem. Consulte os termos do JUCE antes de redistribuir o plugin.
