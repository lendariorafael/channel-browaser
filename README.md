# Channel Browser

Mini-host de instrumentos para Windows x64, desenvolvido em C++ e JUCE como VST3 Instrument. O plugin recebe MIDI do host e encaminha o áudio do instrumento selecionado para a saída do canal.

## Instalação

Na execução aprovada de **Build Channel Browser**, descarrega **Channel-Browser-Windows-x64** em Artifacts. Extrai o ZIP e copia a pasta completa **Channel Browser.vst3** para `C:\Program Files\Common Files\VST3`. Mantém a pasta Contents e o scanner incluído no pacote. Fecha o FL Studio antes de substituir uma versão anterior. Atualiza a lista de plugins VST3 no FL Studio e insere Channel Browser no Channel Rack.

## Utilização

A deteção inicia automaticamente. Usa a pesquisa, fabricante, favoritos e ordenação para encontrar instrumentos. Adiciona pastas com **+ Pasta** e usa **Atualizar** para repetir a deteção. Clica num cartão para carregar o instrumento. A primeira abertura sem miniatura abre a janela do instrumento e tenta guardar uma captura real. Usa **Janela** para mostrar ou esconder a interface e **Capturar** para repetir a captura. A captura tenta primeiro a janela visível e depois a renderização da janela pelo Windows. Mantém a janela do instrumento aberta e desobstruída se for necessário repetir. Algumas interfaces aceleradas por GPU podem impedir a captura.

As miniaturas são guardadas em `%APPDATA%\ChannelBrowser\Thumbnails`. Favoritos, notas, contagens e pastas ficam em `%APPDATA%\ChannelBrowser`. A sessão guarda a identificação e o estado do instrumento carregado.

## Compatibilidade

O pacote Windows x64 inclui deteção e hosting VST3. A deteção utiliza os metadados de instrumento e exige canais de saída de áudio. O instrumento carregado também tem de aceitar MIDI. A deteção corre num processo separado.

O suporte VST2 é opcional e requer um SDK VST2 licenciado durante a compilação. Sem esse SDK, o pacote não deteta VST2. A compilação padrão na nuvem não inclui esse SDK. Plugins de 32 bits não podem ser carregados neste host de 64 bits.

O carregamento de instrumentos de terceiros ocorre dentro do processo da DAW. A compatibilidade varia com o instrumento e com o host. O funcionamento no FL Studio e as capturas de interfaces específicas precisam de teste no computador de destino.

## Compilação

O GitHub Actions compila automaticamente em Windows x64. Não precisas de instalar Visual Studio, CMake ou JUCE no computador para utilizar o artefacto. O build inclui um teste com um instrumento VST3 de exemplo. Para compilações que já disponham de um SDK VST2 autorizado, define `CHANNEL_BROWSER_VST2_SDK` no CMake.

O JUCE é obtido durante a compilação. Consulta os termos de licenciamento do JUCE antes de distribuir o plugin.

## Verificação automática

O build verifica um instrumento VST3 de teste, o encaminhamento MIDI e áudio no próprio Channel Browser, a reposição da sessão e a captura de uma janela nativa. A interface de cada instrumento de terceiros e a integração no FL Studio continuam a depender do computador de destino.
