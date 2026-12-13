# Roswell Pod Color Development System

**For the Roswell Pod Escape & Roswell Pod Color Escape Systems**

ZENTEC INDUSTRIAL GROUP

---

## §1.0 Introduction

This document introduces the Roswell Pod Color Development System, hereafter called
the System. It is intended for the programmer who is to write programs for the
Roswell Pod Color Escape System, hereafter called the Unit.

The System comprises the Roswell Color Software Development Kit, hereafter called
the Kit, together with the editors and the supplements which accompany it. Each
part is maintained separately and is described fully by its own documentation.
This document lists the parts, and directs the programmer to that documentation.

## §2.0 Contents of the System

The System is supplied as the following parts.

| Item | Description |
| --- | --- |
| `sdk/` | The Kit: the library which reproduces the Unit, the source of the Unit's firmware, the reference manual, and the programming guide |
| `tools/` | The art editor and the audio editor, which prepare a program's pictures, music, and sound effects as C source |
| `pod-link/` | The link port, by which two Units are connected by cable. It is supplied as a supplement, and is not yet a part of the Kit's library |
| `LICENSE` | The terms under which the System is released |

## §3.0 Order of Reading

The programmer should read the introduction to the Kit first, as it describes the
Unit and the principles by which every part of the System operates. The editors
and the supplements are read as the program requires them.

| Document | Read it |
| --- | --- |
| [`sdk/README.md`](sdk/README.md) | First: the Unit, the contents of the Kit, and its principles of operation |
| [`sdk/GUIDE.md`](sdk/GUIDE.md) | Second: a first program, and each of the Unit's facilities by example |
| [`sdk/USAGE.md`](sdk/USAGE.md) | For reference: every function, limit, and data format of the Kit |
| [`tools/README.md`](tools/README.md) | When the program's pictures and sound are prepared |
| [`pod-link/README.md`](pod-link/README.md) | When two Units are to be connected |

## §4.0 Maintenance of the Parts

Each part of the System is revised by itself, and its revisions are numbered by
itself. A part's number is therefore prefixed by the name of the part, as
`SDK-v1.0.0`, so that the numbers of different parts are not confused.

---

## §About this project

The **Roswell Color** is a fantasy console similar in presentation to 8-bit portable
systems of 1989 to 1993. Games are written in C99 and compiled to WebAssembly with
Emscripten, and they run in a web browser.

This is the central repository for the SDK and supplemental tools and libraries.

### License

Roswell Color is released under the [MIT License](LICENSE).

raylib, which the SDK builds and bundles, is distributed under its own [zlib/libpng
license](https://github.com/raysan5/raylib/blob/master/LICENSE).

### Acknowledgements

Built on [raylib](https://www.raylib.com/) by Ramon Santamaria.

Designed for the [Mall of the Future](https://malloffuture.com).
