# Instalação / Installation / Instalación

[Português](#português-brasil) · [English](#english) · [Español](#español)

## Português (Brasil)

1. Baixe **Alien-Trilogy-360-v0.1.0.zip** na release e extraia a pasta `AlienTrilogy`.
2. Em um PC com Python 3, baixe o código-fonte da mesma release. Importe seu próprio disco de *Alien Trilogy* para PlayStation (EUA, **SLUS-00007**) com o comando abaixo. Mantenha o `.cue` ao lado dos arquivos de imagem que ele referencia.
3. Copie a pasta `GameData/PS1` gerada para dentro de `AlienTrilogy/GameData`. Confirme que existe `AlienTrilogy/GameData/PS1/CD`.
4. Copie `AlienTrilogy` completa para o armazenamento do Xbox 360 compatível com homebrew. Abra `alien.xex` pelo gerenciador de arquivos do Aurora ou pelo dashboard que você usa.
5. Para ativar as explosões com filtragem HD e o Facehugger remasterizado, prepare o `hd360.bin` localmente com o conversor do projeto e coloque-o ao lado de `alien.xex`. Ative **Opções → Melhorias modernas → Texturas HD**.

```sh
python tools/import_pc_ps1.py --disc "Alien Trilogy (USA).cue"
```

Para obter o pacote opcional, siga o [guia de texturas HD](https://github.com/Matherzinho/Alien-Trilogi-HD---Xbox-360-Port/blob/v0.1.0/platform/xbox360/TEXTURAS-HD.md). O conversor usa Python com Pillow e NumPy e gera `platform/xbox360/out/hd360.bin`.

Se já tem uma instalação funcional, extraia a atualização por cima da pasta do port. Preserve `GameData` e `decompilation/user` para manter os dados importados, as configurações e os saves. O ZIP inclui o executável, as traduções e o remaster do Facehugger fornecido pelo autor do port.

## English

1. Download **Alien-Trilogy-360-v0.1.0.zip** from the release and extract the `AlienTrilogy` folder.
2. On a PC with Python 3, download the source code for the same release. Import your own US PlayStation disc of *Alien Trilogy* (**SLUS-00007**) with the command below. Keep the `.cue` next to the disc image files it references.
3. Copy the generated `GameData/PS1` folder into `AlienTrilogy/GameData`. Check that `AlienTrilogy/GameData/PS1/CD` exists.
4. Copy the complete `AlienTrilogy` folder to the storage of a homebrew-capable Xbox 360. Launch `alien.xex` from Aurora's file manager or your dashboard.
5. For HD-filtered explosions and the remastered Facehugger, prepare `hd360.bin` locally with the project's converter and put it next to `alien.xex`. Enable **Options → Modern Enhancements → HD Textures**.

```sh
python tools/import_pc_ps1.py --disc "Alien Trilogy (USA).cue"
```

For the optional pack, follow the [HD texture guide](https://github.com/Matherzinho/Alien-Trilogi-HD---Xbox-360-Port/blob/v0.1.0/platform/xbox360/TEXTURAS-HD.md). The converter uses Python with Pillow and NumPy and writes `platform/xbox360/out/hd360.bin`.

To update an existing installation, extract the update over the port folder. Keep `GameData` and `decompilation/user` to preserve your imported data, settings, and saves. The ZIP includes the executable, translations, and the Facehugger remaster supplied by the port author.

## Español

1. Descarga **Alien-Trilogy-360-v0.1.0.zip** de la publicación y extrae la carpeta `AlienTrilogy`.
2. En un PC con Python 3, descarga el código fuente de la misma versión. Importa tu propio disco de *Alien Trilogy* para PlayStation de EE. UU. (**SLUS-00007**) con el comando siguiente. Conserva el `.cue` junto a los archivos de imagen del disco que referencia.
3. Copia la carpeta generada `GameData/PS1` en `AlienTrilogy/GameData`. Comprueba que exista `AlienTrilogy/GameData/PS1/CD`.
4. Copia toda la carpeta `AlienTrilogy` al almacenamiento de una Xbox 360 compatible con homebrew. Abre `alien.xex` desde el administrador de archivos de Aurora o desde el dashboard que uses.
5. Para activar las explosiones con filtrado HD y el Facehugger remasterizado, prepara `hd360.bin` localmente con el conversor del proyecto y colócalo junto a `alien.xex`. Activa **Opciones → Mejoras modernas → Texturas HD**.

```sh
python tools/import_pc_ps1.py --disc "Alien Trilogy (USA).cue"
```

Para el paquete opcional, consulta la [guía de texturas HD](https://github.com/Matherzinho/Alien-Trilogi-HD---Xbox-360-Port/blob/v0.1.0/platform/xbox360/TEXTURAS-HD.md). El conversor usa Python con Pillow y NumPy y genera `platform/xbox360/out/hd360.bin`.

Para actualizar una instalación existente, extrae la actualización sobre la carpeta del port. Conserva `GameData` y `decompilation/user` para mantener los datos importados, la configuración y las partidas guardadas. El ZIP incluye el ejecutable, las traducciones y el Facehugger remasterizado por el autor del port.
