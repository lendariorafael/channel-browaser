# Channel Browser

Mini-host de instrumentos para Windows x64, desenvolvido em C++ e JUCE como VST3 Instrument. O plugin recebe MIDI do host e encaminha o áudio do instrumento selecionado para a saída do canal.

## Instalação

Na execução aprovada de **Build Channel Browser**, descarrega **Channel-Browser-Windows-x64** em Artifacts. Extrai o ZIP e copia a pasta completa **Channel Browser.vst3** para `C:\Program Files\Common Files\VST3`. Mantém a pasta Contents e o scanner incluído no pacote. Fecha o FL Studio antes de substituir uma versão anterior. Atualiza a lista de plugins VST3 no FL Studio e insere Channel Browser no Channel Rack.

## Utilização

A biblioteca separa **Instrumentos**, **Efeitos** e **Outros**. A opção **Todos** mostra a lista completa. Usa a pesquisa, o fabricante, a ordenação e o filtro **Favoritos** para encontrar plugins.

Clica na estrela para adicionar ou remover um favorito. O menu de cada cartão, disponível nos três pontos ou com o botão direito do rato, permite editar notas e remover o plugin do navegador. Usa **Removidos** para recuperar cartões. A remoção do navegador mantém o plugin instalado e conserva os seus dados.

**Adicionar** permite escolher um plugin VST3 ou uma pasta. **Atualizar** procura alterações e reutiliza os resultados guardados. Os cartões de plugins desinstalados permanecem na biblioteca e apresentam um aviso ao tentar abrir.

Clica num cartão para carregar o plugin. A janela do plugin pode ser mostrada ou escondida com **Janela**. **Capturar** guarda uma imagem da janela quando a captura é suportada. Algumas interfaces aceleradas por GPU podem impedir a captura.

Os dados ficam em `%APPDATA%\\ChannelBrowser` e as imagens em `%APPDATA%\\ChannelBrowser\\Thumbnails`. O catálogo guarda nomes, caminhos, favoritos, notas e contagens. O estado do plugin carregado é guardado na sessão.

## Compatibilidade

A versão Windows x64 suporta VST3. A deteção usa processos auxiliares e reutiliza os resultados anteriores. Os instrumentos recebem MIDI. Os efeitos precisam de uma entrada de áudio ativa e de encaminhamento de áudio no host. A disponibilidade desse encaminhamento depende da DAW.

O suporte VST2 é opcional e requer um SDK VST2 licenciado durante a compilação. A compilação padrão não inclui esse SDK. Plugins de 32 bits não podem ser carregados nesta versão de 64 bits.

O carregamento de plugins de terceiros ocorre dentro do processo da DAW. A compatibilidade e a captura de interfaces específicas devem ser confirmadas no computador de destino.

## Compilação

O GitHub Actions compila automaticamente em Windows x64. Não precisas de instalar Visual Studio, CMake ou JUCE no computador para utilizar o artefacto. O build inclui um teste com um instrumento VST3 de exemplo. Para compilações que já disponham de um SDK VST2 autorizado, define `CHANNEL_BROWSER_VST2_SDK` no CMake.

O JUCE é obtido durante a compilação. Consulta os termos de licenciamento do JUCE antes de distribuir o plugin.

## Verificação automática

O build verifica um instrumento VST3 de teste, o encaminhamento MIDI e áudio no próprio Channel Browser, a reposição da sessão e a captura de uma janela nativa. A interface de cada instrumento de terceiros e a integração no FL Studio continuam a depender do computador de destino.
