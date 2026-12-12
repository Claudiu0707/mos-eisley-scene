# Tatooine - Mos Eisley (OpenGL Scene)

An interactive 3D OpenGL scene recreating a Star Wars Tatooine / Mos Eisley settlement in C++ with GLFW, GLEW, and GLM. The scene features a desert skybox, directional sunlight, point lights, optional flat shading and wireframe/point render modes, radial ground collision detection, and animated entities including R2-D2, a 3-ship TIE Fighter squadron, a walking AT-ST, and a user-controllable Millennium Falcon.

---

## Scene & Footage Gallery

![Footage 01](footage/footage01.png)
![Footage 02](footage/footage02.png)
![Footage 03](footage/footage03.png)
![Footage 04](footage/footage04.png)
![Footage 05](footage/footage05.png)
![Footage 06](footage/footage06.png)
![Footage 07](footage/footage07.png)
![Footage 08](footage/footage08.png)
![Footage 09](footage/footage09.png)
![Footage 10](footage/footage10.png)
![Footage 11](footage/footage11.png)
![Footage 12](footage/footage12.png)
![Footage 13](footage/footage13.png)
![Footage 14](footage/footage14.png)
---

## Installation Guide (Linux)

### System Dependencies (Ubuntu / Debian)
Install a C++ compiler, CMake, OpenGL, GLEW, and GLFW development packages:

```bash
sudo apt install -y build-essential cmake libgl1-mesa-dev libglew-dev libglfw3-dev git
```



## Keyboard & Mouse Manual

### Camera & Navigation
| Input | Action |
| :--- | :--- |
| **Mouse move** | Look around (yaw and pitch) |
| **W / A / S / D** | Move forward, left, backward, and right |
| **Left Shift** (hold) | Sprint (`CAMERA_SPRINT_SPEED`) while held; returns to normal speed on release |
| **F** | Toggle flight mode (`canFly`), unlocking vertical movement and disabling ground collision checks |
| **C** | Start / stop the automated presentation tour of the scene (manual camera control is disabled while it runs) |
| **Esc** | Close the application window |

### Rendering & Shading Modes
| Input | Action |
| :--- | :--- |
| **1** | Solid fill render mode (`GL_FILL`) |
| **2** | Wireframe render mode (`GL_LINE`) |
| **3** | Point render mode (`GL_POINT`) |
| **4** | Smooth shading (`flatShading = 0`) |
| **5** | Flat shading (`flatShading = 1`) |

### Time of Day
| Input | Action |
| :--- | :--- |
| **N** (hold) | Move the sun backward (changes the light, shadows, and skybox from day to night) |
| **M** (hold) | Move the sun forward |

### Millennium Falcon Controls
| Input | Action |
| :--- | :--- |
| **Up / Down Arrow** | Move the Millennium Falcon along the Z-axis |
| **Left / Right Arrow** | Move the Millennium Falcon along the X-axis |
| **Q / E** | Rotate the Millennium Falcon counter-clockwise / clockwise around its local Y-axis |
