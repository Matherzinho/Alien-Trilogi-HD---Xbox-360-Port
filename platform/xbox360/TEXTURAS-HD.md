# Texturas HD no Xbox 360

Pacote de Electronic_Rave para SLUS-00007, obtido na [versão de PC v0.9.7.1-beta](https://github.com/Atlantean98/Alien-Trilogy-Enhanced-Version/releases/tag/v0.9.7.1-beta). Os créditos originais estão em HD-Readme.txt. Uso local.

Em Opções → Melhorias modernas → Texturas HD, selecione Sim ou Não. A escolha é gravada em settings.cfg. Deixe a filtragem de texturas desligada para manter a aparência recomendada pelo autor.

## Recriar o pacote

Com Python, Pillow e NumPy, execute na raiz do projeto:

    python tools/hd360.py console-logs/hd01/v0.9.7.1-beta.zip

O conversor usa textures/index.txt e grava hd360.bin e HD-Readme.txt em platform/xbox360/out. O script package.sh inclui os dois no pacote. O arquivo binário contém apenas os blocos substitutos, a 2× por eixo. Precisa dos dados originais do jogo. Os arquivos do mod ficam fora do git.

O carregador lê as páginas do cenário na entrada da fase, até 32 MiB. O orçamento total de substituições é de cerca de 40 MiB. O jogo usa a imagem original quando não há uma substituição disponível. Os sprites são lidos no primeiro uso. Para medir o custo, procure HD02 no log. O contador de sprites inclui o HUD.

O teste da campanha usou tour.txt com 0 99 120 30. O teste do primeiro mapa do Extermínio usou 1001 1 900 30. Os resultados estão em console-logs/hd01/. Não deixe tour.txt ou capture.txt ao lado do executável.
