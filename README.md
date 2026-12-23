# Alien Trilogy 360

**Português (Brasil)** · [English](README.en.md) · [Español](README.es.md)

Port comunitário de *Alien Trilogy* para Xbox 360, desenvolvido por Matheus. O código parte de [Alien Trilogy: Enhanced Version](https://github.com/Atlantean98/Alien-Trilogy-Enhanced-Version), de Atlantean / NobleElite. O port executa a lógica nativamente e usa os dados da edição americana de PlayStation (SLUS-00007) importados do seu próprio disco.

## Estado do projeto

- Campanha com progressão, checkpoints e a opção de salvar durante uma missão.
- Controles com sensibilidade e zonas mortas independentes para os dois analógicos.
- Texturas e vídeos aprimorados opcionais. O código inclui suporte aos quadros HD do ataque do Facehugger e filtragem das explosões de perto.
- A varredura automatizada abriu 36 mapas no Xbox 360. Checkpoints foram testados nas 35 missões. A campanha completa jogada do início ao fim ainda precisa de validação.

## Compilar

Em um ambiente Linux com Python 3, CMake, Ninja e um toolchain Xbox 360 compatível com o projeto:

```sh
python3 tools/import_pc_ps1.py --disc "/caminho/Alien Trilogy (USA).cue"
bash platform/xbox360/build.sh
bash platform/xbox360/package.sh
```

O script de build procura o SDK em `~/xsdk`. Use a variável `XSDK` para indicar outro caminho. O pacote local sai em `dist/AlienTrilogy`.

O [guia de texturas HD](platform/xbox360/TEXTURAS-HD.md) explica a conversão de um pacote compatível. Os dados do disco, texturas, vídeos e executáveis do jogo ficam fora deste repositório.

## Créditos e licença

Port para Xbox 360 por Matheus. Código-base por Atlantean / NobleElite, sob a [licença MIT](LICENSE). *Alien Trilogy* (1996) foi desenvolvido pela Probe Entertainment e publicado pela Acclaim. Este é um projeto de fãs independente.
