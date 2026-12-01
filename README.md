# A-Heart-For-You
用 C++ 和 OpenGL，使用光线追踪技术，把数学方程变成一颗立体的心。
<img width="2560" height="1600" alt="image" src="https://github.com/user-attachments/assets/7ecee09b-4a49-4348-9222-ad543fb7a1a5" />
## 依赖环境

本项目需要以下开发环境和依赖库：

- C++17 或更高版本
- OpenGL 3.3 Core Profile（核心配置文件）
- [GLFW](https://www.glfw.org/) —— 用于创建窗口和处理用户输入
- [GLAD](https://glad.dav1d.de/) —— 用于加载 OpenGL 函数

本仓库不包含上述依赖库，请自行下载并配置相关依赖后再进行编译。

**注意：** 本项目使用的是 GLAD 2，头文件引用方式为 `#include <glad/gl.h>`。请确保生成的是适用于 OpenGL 3.3 Core Profile 的 GLAD 加载器。

## 编译与运行

1. 安装 GLFW 并生成 GLAD 加载器。
2. 在 Visual Studio 中创建一个 C++ 项目。
3. 将 `src/main.cpp` 添加到项目中。
4. 配置头文件包含目录和库文件目录。
5. 链接 GLFW 和 `opengl32.lib`，并将生成的 GLAD 源文件加入编译。
6. 编译并运行项目。
