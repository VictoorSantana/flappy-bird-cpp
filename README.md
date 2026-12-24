# Flappy Bird Clone

Clone simples do Flappy Bird feito em C++ com SDL2.

## Funcionalidades

- Fundo estatico e plataforma do rodape rolando em loop
- Passaro animado (3 frames) com gravidade, pulo e rotacao conforme a velocidade
- Pares de canos com vao em altura aleatoria, reposicionados ao sair da tela
- Colisao com canos e com a plataforma, e reinicio com um clique
- Placar no topo da tela, desenhado com os sprites de numeros
- Botao de pause/play e logo na tela de pausa
- Efeitos sonoros (pulo, ponto e colisao)
- Suporte a mouse e a toque (touchscreen)

## Como jogar

- Clique (ou toque) na tela para o passaro pular
- Botao de pause no canto superior esquerdo pausa o jogo
- Na pausa, clique no botao de play para continuar
- Depois de bater, clique para reiniciar

O jogo comeca pausado: clique no play para iniciar.

## Requisitos

- Windows
- Visual Studio com a carga de trabalho "Desenvolvimento para desktop com C++" (toolset v145)

As dependencias ja estao incluidas em `third_party/`, nao e preciso instalar nada:

| Biblioteca | Uso |
|---|---|
| [SDL2](https://github.com/libsdl-org/SDL) 2.32.10 | Janela, renderizacao e eventos |
| [stb_image](https://github.com/nothings/stb) | Carregar o PNG de sprites |
| [miniaudio](https://github.com/mackron/miniaudio) | Tocar os sons MP3 |

## Como rodar

1. Abra `FlappyBirdClone.slnx` no Visual Studio
2. Selecione a configuracao `Debug` ou `Release` e a plataforma `x64`
3. Execute com `Ctrl + F5`

Ou pela linha de comando:

```
msbuild FlappyBirdClone.slnx /p:Configuration=Release /p:Platform=x64
x64\Release\FlappyBirdClone.exe
```

O build copia automaticamente `SDL2.dll` e a pasta `assets` para o lado do `.exe`.

## Android

O mesmo codigo (`FlappyBirdClone/*.cpp`) compila para Android com o NDK, usando o projeto Gradle em `android/`.

Requisitos: Android SDK (platform 36, build-tools, NDK 30.0.16248370, CMake 4.4.5), JDK 21 e as variaveis `JAVA_HOME` e `ANDROID_HOME`. Crie `android/local.properties` com `sdk.dir=<caminho do SDK>` se o Gradle nao achar o SDK.

```
cd android
gradlew.bat assembleDebug
```

O APK sai em `android/app/build/outputs/apk/debug/app-debug.apk` (arm64-v8a e x86_64). Para instalar e abrir no emulador ou celular com depuracao USB:

```
adb install -r app\build\outputs\apk\debug\app-debug.apk
adb shell am start -n com.victor.flappybird/.FlappyActivity
```

Os assets sao lidos direto de `FlappyBirdClone/assets/` (empacotados no APK), sem copia.

## Estrutura

```
FlappyBirdClone/
  FlappyBirdClone.slnx
  FlappyBirdClone/
    FlappyBirdClone.cpp    Loop do jogo, fisica, canos, desenho e sons
    PointerInput.h/.cpp    Utilitario de clique de mouse e toque
    assets/                Sprites (miscellaneous.png) e sons (sfx_*.mp3)
  third_party/             SDL2 (binarios Windows e codigo-fonte), stb_image e miniaudio
  android/                 Projeto Gradle/CMake para gerar o APK
```

## Ajustes rapidos

Em `FlappyBirdClone.cpp`, no inicio do `main`:

- `speed`: velocidade da plataforma e dos canos
- `gravity` e `jumpVelocity`: fisica do passaro
- `gapH`: tamanho do vao entre os canos
- `pipeSpacing`: distancia horizontal entre os pares de canos
