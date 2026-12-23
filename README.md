# Alien Trilogy 360

**PortuguÃªs (Brasil)** Â· [English](README.en.md) Â· [EspaÃ±ol](README.es.md)

Port comunitÃ¡rio de *Alien Trilogy* para Xbox 360, desenvolvido por Matheus. O cÃ³digo parte de [Alien Trilogy: Enhanced Version](https://github.com/Atlantean98/Alien-Trilogy-Enhanced-Version), de Atlantean / NobleElite. O port executa a lÃ³gica nativamente e usa os dados da ediÃ§Ã£o americana de PlayStation (SLUS-00007) importados do seu prÃ³prio disco.

## Estado do projeto

- Campanha com progressÃ£o, checkpoints e a opÃ§Ã£o de salvar durante uma missÃ£o.
- Controles com sensibilidade e zonas mortas independentes para os dois analÃ³gicos.
- Texturas e vÃ­deos aprimorados opcionais. O cÃ³digo inclui suporte aos quadros HD do ataque do Facehugger e filtragem das explosÃµes de perto.
- A varredura automatizada abriu 36 mapas no Xbox 360. Checkpoints foram testados nas 35 missÃµes. A campanha completa jogada do inÃ­cio ao fim ainda precisa de validaÃ§Ã£o.

## Compilar

Em um ambiente Linux com Python 3, CMake, Ninja e um toolchain Xbox 360 compatÃ­vel com o projeto:

```sh
python3 tools/import_pc_ps1.py --disc "/caminho/Alien Trilogy (USA).cue"
bash platform/xbox360/build.sh
bash platform/xbox360/package.sh
```

O script de build procura o SDK em `~/xsdk`. Use a variÃ¡vel `XSDK` para indicar outro caminho. O pacote local sai em `dist/AlienTrilogy`.

O [guia de texturas HD](platform/xbox360/TEXTURAS-HD.md) explica a conversÃ£o de um pacote compatÃ­vel. Os dados do disco, texturas, vÃ­deos e executÃ¡veis do jogo ficam fora deste repositÃ³rio.

## CrÃ©ditos e licenÃ§a

Port para Xbox 360 por Matheus. CÃ³digo-base por Atlantean / NobleElite, sob a [licenÃ§a MIT](LICENSE). *Alien Trilogy* (1996) foi desenvolvido pela Probe Entertainment e publicado pela Acclaim. Este Ã© um projeto de fÃ£s independente.

## Canais

[Matherzin](https://www.youtube.com/@matherzin) · [Lil Matt](https://www.youtube.com/@LilMattGaming)

[Guia de instalação](INSTALL.md)
