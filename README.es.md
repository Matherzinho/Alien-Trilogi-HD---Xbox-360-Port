# Alien Trilogy 360

[PortuguÃªs (Brasil)](README.md) Â· [English](README.en.md) Â· **EspaÃ±ol**

AdaptaciÃ³n comunitaria de *Alien Trilogy* para Xbox 360 desarrollada por Matheus, basada en [Alien Trilogy: Enhanced Version](https://github.com/Atlantean98/Alien-Trilogy-Enhanced-Version) de Atlantean / NobleElite. La lÃ³gica del juego se ejecuta de forma nativa y utiliza datos importados de tu propio disco estadounidense de PlayStation (SLUS-00007).

## Estado del proyecto

- ProgresiÃ³n de campaÃ±a, puntos de control y guardado opcional durante las misiones.
- Sensibilidad y zonas muertas independientes para ambos joysticks analÃ³gicos.
- Texturas y vÃ­deos mejorados opcionales. El cÃ³digo admite fotogramas HD para el ataque del Facehugger y filtrado de las explosiones de cerca.
- Las pruebas automatizadas abrieron 36 mapas en Xbox 360 y validaron los puntos de control de las 35 misiones. AÃºn queda pendiente jugar la campaÃ±a completa de principio a fin.

## CompilaciÃ³n

Usa un entorno Linux con Python 3, CMake, Ninja y una cadena de herramientas de Xbox 360 compatible con el proyecto.

```sh
python3 tools/import_pc_ps1.py --disc "/ruta/Alien Trilogy (USA).cue"
bash platform/xbox360/build.sh
bash platform/xbox360/package.sh
```

El script busca el SDK en `~/xsdk`. Define `XSDK` para usar otra ruta. El paquete local se genera en `dist/AlienTrilogy`.

La [guÃ­a de texturas HD](platform/xbox360/TEXTURAS-HD.md) explica cÃ³mo convertir un paquete compatible. Los datos del disco, texturas, vÃ­deos y ejecutables del juego quedan fuera del repositorio.

## CrÃ©ditos y licencia

AdaptaciÃ³n para Xbox 360 por Matheus. CÃ³digo base de Atlantean / NobleElite bajo la [licencia MIT](LICENSE). *Alien Trilogy* (1996) fue desarrollado por Probe Entertainment y publicado por Acclaim. Este es un proyecto independiente de aficionados.

## Canales

[Matherzin](https://www.youtube.com/@matherzin) · [Lil Matt](https://www.youtube.com/@LilMattGaming)

[Guía de instalación](INSTALL.md)
