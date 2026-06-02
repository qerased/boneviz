# BoneViz

Minimal Qt/C++ skeleton visualization tool.

## Requirements

- C++20 compiler
- CMake 3.20+
- Qt 6 with `Widgets`, `OpenGLWidgets`, and `OpenGL`
- assimp

On Ubuntu/Debian:

```bash
sudo apt update
sudo apt install build-essential cmake qt6-base-dev libassimp-dev
```

## Get The Code

```bash
git clone git@github.com:qerased/boneviz.git
cd boneviz
```

If the repository is already cloned:

```bash
git pull
```

## Build

```bash
cmake -S . -B build
cmake --build build -j
```

## Run

```bash
./build/boneviz
```
