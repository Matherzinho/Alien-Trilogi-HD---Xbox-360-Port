# Alien Trilogy 360

[Português (Brasil)](README.md) · [English](README.en.md) · **Español**

Adaptación comunitaria de *Alien Trilogy* para Xbox 360 desarrollada por Matheus, basada en [Alien Trilogy: Enhanced Version](https://github.com/Atlantean98/Alien-Trilogy-Enhanced-Version) de Atlantean / NobleElite. La lógica del juego se ejecuta de forma nativa y utiliza datos importados de tu propio disco estadounidense de PlayStation (SLUS-00007).

## Estado del proyecto

- Progresión de campaña, puntos de control y guardado opcional durante las misiones.
- Sensibilidad y zonas muertas independientes para ambos joysticks analógicos.
- Texturas y vídeos mejorados opcionales. El código admite fotogramas HD para el ataque del Facehugger y filtrado de las explosiones de cerca.
- Las pruebas automatizadas abrieron 36 mapas en Xbox 360 y validaron los puntos de control de las 35 misiones. Aún queda pendiente jugar la campaña completa de principio a fin.

## Compilación

Usa un entorno Linux con Python 3, CMake, Ninja y una cadena de herramientas de Xbox 360 compatible con el proyecto.

```sh
python3 tools/import_pc_ps1.py --disc "/ruta/Alien Trilogy (USA).cue"
bash platform/xbox360/build.sh
bash platform/xbox360/package.sh
```

El script busca el SDK en `~/xsdk`. Define `XSDK` para usar otra ruta. El paquete local se genera en `dist/AlienTrilogy`.

La [guía de texturas HD](platform/xbox360/TEXTURAS-HD.md) explica cómo convertir un paquete compatible. Los datos del disco, texturas, vídeos y ejecutables del juego quedan fuera del repositorio.

## Créditos y licencia

Adaptación para Xbox 360 por Matheus. Código base de Atlantean / NobleElite bajo la [licencia MIT](LICENSE). *Alien Trilogy* (1996) fue desarrollado por Probe Entertainment y publicado por Acclaim. Este es un proyecto independiente de aficionados.
