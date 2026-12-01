// Stripe fix: stable equivalent heart field and normals, bracketed intersection.
// Requires the same GLAD / GLFW setup as the original program.

#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <iostream>
#include <cmath>

using namespace std;

const float PI = 3.14159265358979323846f;

// ============================================================
// Vector
// ============================================================

struct Vec3
{
    float x, y, z;

    Vec3() : x(0), y(0), z(0) {}

    Vec3(float X, float Y, float Z)
        : x(X), y(Y), z(Z) {
    }

    Vec3 operator+(const Vec3& v) const
    {
        return Vec3(x + v.x, y + v.y, z + v.z);
    }

    Vec3 operator-(const Vec3& v) const
    {
        return Vec3(x - v.x, y - v.y, z - v.z);
    }

    Vec3 operator*(float s) const
    {
        return Vec3(x * s, y * s, z * s);
    }
};

float dot(const Vec3& a, const Vec3& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vec3 cross(const Vec3& a, const Vec3& b)
{
    return Vec3(
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    );
}

Vec3 normalize(const Vec3& v)
{
    float len = sqrt(dot(v, v));

    if (len < 0.000001f)
        return Vec3(0, 0, 0);

    return v * (1.0f / len);
}

// ============================================================
// Camera
// ============================================================

class Camera
{
public:

    Vec3 position;

    float yaw;
    float pitch;

    float speed;
    float sensitivity;

    bool firstMouse;

    double lastMouseX;
    double lastMouseY;

    Camera()
    {
        position = Vec3(0.0f, 0.0f, 5.0f);

        yaw = -90.0f;
        pitch = 0.0f;

        speed = 3.0f;
        sensitivity = 0.12f;

        firstMouse = true;

        lastMouseX = 0;
        lastMouseY = 0;
    }

    Vec3 getForward()
    {
        float y = yaw * PI / 180.0f;
        float p = pitch * PI / 180.0f;

        return normalize(Vec3(
            cos(p) * cos(y),
            sin(p),
            cos(p) * sin(y)
        ));
    }

    Vec3 getRight()
    {
        return normalize(cross(
            getForward(),
            Vec3(0, 1, 0)
        ));
    }

    Vec3 getUp()
    {
        return normalize(cross(
            getRight(),
            getForward()
        ));
    }

    void processMouse(double xpos, double ypos)
    {
        if (firstMouse)
        {
            lastMouseX = xpos;
            lastMouseY = ypos;

            firstMouse = false;
            return;
        }

        float dx = float(xpos - lastMouseX);
        float dy = float(lastMouseY - ypos);

        lastMouseX = xpos;
        lastMouseY = ypos;

        yaw += dx * sensitivity;
        pitch += dy * sensitivity;

        if (pitch > 89.0f)
            pitch = 89.0f;

        if (pitch < -89.0f)
            pitch = -89.0f;
    }

    void processKeyboard(GLFWwindow* window, float dt)
    {
        float velocity = speed * dt;

        Vec3 forward = getForward();
        Vec3 right = getRight();

        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
            position = position + forward * velocity;

        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
            position = position - forward * velocity;

        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
            position = position - right * velocity;

        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
            position = position + right * velocity;

        if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
            position.y += velocity;

        if (glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS)
            position.y -= velocity;
    }
};

Camera camera;

int screenWidth = 1280;
int screenHeight = 720;

// ============================================================
// Fullscreen Vertex Shader
// ============================================================

const char* vertexShaderSource = R"(
#version 330 core

out vec2 vUV;

void main()
{
    vec2 positions[3] = vec2[](
        vec2(-1.0, -1.0),
        vec2( 3.0, -1.0),
        vec2(-1.0,  3.0)
    );

    vec2 p = positions[gl_VertexID];

    gl_Position = vec4(p, 0.0, 1.0);

    vUV = p * 0.5 + 0.5;
}
)";

// ============================================================
// PASS 1: Heart Ray Tracing + Lambert Lighting
// ============================================================

const char* heartFragmentShader = R"(
#version 330 core

out vec4 FragColor;

uniform vec3 uCameraPos;
uniform vec3 uCameraForward;
uniform vec3 uCameraRight;
uniform vec3 uCameraUp;

uniform vec2 uResolution;
uniform float uTanHalfFov;

// Lighting uniforms
uniform vec3 uLightDirection;
uniform vec3 uLightColor;
uniform vec3 uAmbientColor;
uniform float uAmbientStrength;

// ============================================================
// World -> Heart local coordinates
// ============================================================

vec3 worldToHeart(vec3 p)
{
    return vec3(
        p.x,
        -p.z,
        p.y
    );
}

// ============================================================
// Heart implicit function
// ============================================================

float heartF(vec3 p)
{
    float A = p.x * p.x + 2.25 * p.y * p.y
            + p.z * p.z - 1.0;
    float B = p.x * p.x + (9.0 / 80.0) * p.y * p.y;

    // Equivalent zero set to A^3 - B*z^3, without the equator's
    // triple-root degeneracy. This is an implicit field, not an SDF.
    return A - p.z * pow(B, 1.0 / 3.0);
}

// ============================================================
// Gradient of implicit function
// ============================================================

vec3 heartGradient(vec3 p)
{
    float x = p.x;
    float y = p.y;
    float z = p.z;
    float B = x * x + (9.0 / 80.0) * y * y;

    // The actual axial tips need a finite shading convention.
    if (B < 1e-12)
        return vec3(0.0, 0.0, z >= 0.0 ? 1.0 : -1.0);

    float c = pow(B, 1.0 / 3.0);
    float c2 = c * c;

    // 3*c^2 * grad(heartF): same normal direction, no division.
    return vec3(
        6.0 * x * c2 - 2.0 * x * z,
        13.5 * y * c2 - (9.0 / 40.0) * y * z,
        6.0 * z * c2 - 3.0 * B
    );
}

// ============================================================
// Ray - AABB intersection
// ============================================================

bool intersectAABB(
    vec3 ro,
    vec3 rd,
    out float tEnter,
    out float tExit
)
{
    vec3 boxMin = vec3(-2.0, -2.0, -1.3);
    vec3 boxMax = vec3( 2.0,  2.0,  1.3);

    tEnter = -1e20;
    tExit = 1e20;

    if (abs(rd.x) < 0.000001)
    {
        if (ro.x < boxMin.x || ro.x > boxMax.x)
            return false;
    }
    else
    {
        float a = (boxMin.x - ro.x) / rd.x;
        float b = (boxMax.x - ro.x) / rd.x;

        tEnter = max(tEnter, min(a, b));
        tExit = min(tExit, max(a, b));
    }

    if (abs(rd.y) < 0.000001)
    {
        if (ro.y < boxMin.y || ro.y > boxMax.y)
            return false;
    }
    else
    {
        float a = (boxMin.y - ro.y) / rd.y;
        float b = (boxMax.y - ro.y) / rd.y;

        tEnter = max(tEnter, min(a, b));
        tExit = min(tExit, max(a, b));
    }

    if (abs(rd.z) < 0.000001)
    {
        if (ro.z < boxMin.z || ro.z > boxMax.z)
            return false;
    }
    else
    {
        float a = (boxMin.z - ro.z) / rd.z;
        float b = (boxMax.z - ro.z) / rd.z;

        tEnter = max(tEnter, min(a, b));
        tExit = min(tExit, max(a, b));
    }

    if (tExit < tEnter || tExit < 0.0)
        return false;

    return true;
}

// ============================================================
// Ray - Heart intersection
// ============================================================

bool intersectHeart(
    vec3 ro,
    vec3 rd,
    out float hitT
)
{
    float tEnter;
    float tExit;

    if (!intersectAABB(ro, rd, tEnter, tExit))
        return false;

    float tStart = max(tEnter, 0.0);
    float tEnd = tExit;
    if (tStart > tEnd)
        return false;

    float previousT = tStart;
    float previousF = heartF(ro + rd * previousT);
    if (previousF == 0.0)
    {
        hitT = previousT;
        return true;
    }

    const int SAMPLE_COUNT = 512;
    const float HIT_T_EPS = 1e-5;

    for (int i = 1; i <= SAMPLE_COUNT; ++i)
    {
        float currentT = mix(tStart, tEnd,
                             float(i) / float(SAMPLE_COUNT));
        float currentF = heartF(ro + rd * currentT);

        if (currentF == 0.0)
        {
            hitT = currentT;
            return true;
        }

        bool crossed =
            (previousF < 0.0 && currentF > 0.0) ||
            (previousF > 0.0 && currentF < 0.0);

        // Bisection requires a sign-changing interval.
        // A small field value alone is not a distance guarantee.
        if (crossed)
        {
            float a = previousT;
            float b = currentT;
            float fa = previousF;

            for (int j = 0; j < 28; ++j)
            {
                float mid = a + 0.5 * (b - a);
                if (b - a <= HIT_T_EPS || mid == a || mid == b)
                    break;

                float fm = heartF(ro + rd * mid);
                if (fm == 0.0)
                {
                    hitT = mid;
                    return true;
                }

                bool leftCrossed =
                    (fa < 0.0 && fm > 0.0) ||
                    (fa > 0.0 && fm < 0.0);

                if (leftCrossed)
                    b = mid;
                else
                {
                    a = mid;
                    fa = fm;
                }
            }

            hitT = a + 0.5 * (b - a);
            return true;
        }

        previousT = currentT;
        previousF = currentF;
    }

    return false;
}

// ============================================================
// Lambert lighting
// ============================================================

vec3 calculateLighting(vec3 normal)
{
    vec3 N = normalize(normal);
    vec3 L = normalize(uLightDirection);

    float diffuse = max(
        dot(N, L),
        0.0
    );

    vec3 ambient =
        uAmbientColor * uAmbientStrength;

    vec3 direct =
        uLightColor * diffuse;

    return ambient + direct;
}

// ============================================================
// Main
// ============================================================

void main()
{
    vec2 uv =
        gl_FragCoord.xy / uResolution * 2.0 - 1.0;

    float aspect = uResolution.x / uResolution.y;

    uv.x *= aspect;

    vec3 worldRayDirection = normalize(
        uCameraForward
        + uCameraRight * uv.x * uTanHalfFov
        + uCameraUp * uv.y * uTanHalfFov
    );

    vec3 rayOrigin = worldToHeart(uCameraPos);

    vec3 rayDirection = normalize(
        worldToHeart(worldRayDirection)
    );

    float hitT;

    vec3 backgroundColor = vec3(
        0.05,
        0.25,
        0.65
    );

    vec3 heartColor = vec3(
        0.95,
        0.05,
        0.12
    );

    if (intersectHeart(rayOrigin, rayDirection, hitT))
    {
        vec3 hitPoint =
            rayOrigin + rayDirection * hitT;

        // Calculate normal in heart local space.
        vec3 localNormal = normalize(
            heartGradient(hitPoint)
        );

        // Local -> world.
        // Inverse of worldToHeart rotation.
        vec3 worldNormal = normalize(vec3(
            localNormal.x,
            localNormal.z,
            -localNormal.y
        ));

        vec3 lighting = calculateLighting(worldNormal);

        vec3 finalColor = heartColor * lighting;

        FragColor = vec4(finalColor, 1.0);
    }
    else
    {
        FragColor = vec4(backgroundColor, 1.0);
    }
}
)";

// ============================================================
// PASS 2: Brightness-based Outline
// ============================================================

const char* postFragmentShader = R"(
#version 330 core

in vec2 vUV;

out vec4 FragColor;

uniform sampler2D uColorTexture;
uniform vec2 uResolution;

uniform float uBrightnessThreshold;
uniform vec3 uOutlineColor;

float getBrightness(vec3 color)
{
    return dot(
        color,
        vec3(0.2126, 0.7152, 0.0722)
    );
}

void main()
{
    vec2 texel = 1.0 / uResolution;

    vec3 centerColor = texture(
        uColorTexture,
        vUV
    ).rgb;

    float center = getBrightness(centerColor);

    float left = getBrightness(
        texture(
            uColorTexture,
            vUV - vec2(texel.x, 0.0)
        ).rgb
    );

    float right = getBrightness(
        texture(
            uColorTexture,
            vUV + vec2(texel.x, 0.0)
        ).rgb
    );

    float up = getBrightness(
        texture(
            uColorTexture,
            vUV + vec2(0.0, texel.y)
        ).rgb
    );

    float down = getBrightness(
        texture(
            uColorTexture,
            vUV - vec2(0.0, texel.y)
        ).rgb
    );

    float edgeStrength = max(
        max(abs(center - left), abs(center - right)),
        max(abs(center - up), abs(center - down))
    );

    float edge = step(
        uBrightnessThreshold,
        edgeStrength
    );

    vec3 finalColor = mix(
        centerColor,
        uOutlineColor,
        edge
    );

    FragColor = vec4(finalColor, 1.0);
}
)";

// ============================================================
// Shader compilation
// ============================================================

GLuint compileShader(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);

    glShaderSource(shader, 1, &source, NULL);

    glCompileShader(shader);

    GLint success;

    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

    if (!success)
    {
        char infoLog[4096];

        glGetShaderInfoLog(
            shader,
            4096,
            NULL,
            infoLog
        );

        cout << "Shader compilation error:\n";
        cout << infoLog << endl;
    }

    return shader;
}

GLuint createProgram(
    const char* vertexSource,
    const char* fragmentSource
)
{
    GLuint vs = compileShader(
        GL_VERTEX_SHADER,
        vertexSource
    );

    GLuint fs = compileShader(
        GL_FRAGMENT_SHADER,
        fragmentSource
    );

    GLuint program = glCreateProgram();

    glAttachShader(program, vs);
    glAttachShader(program, fs);

    glLinkProgram(program);

    GLint success;

    glGetProgramiv(program, GL_LINK_STATUS, &success);

    if (!success)
    {
        char infoLog[4096];

        glGetProgramInfoLog(
            program,
            4096,
            NULL,
            infoLog
        );

        cout << "Program linking error:\n";
        cout << infoLog << endl;
    }

    glDeleteShader(vs);
    glDeleteShader(fs);

    return program;
}

// ============================================================
// Framebuffer
// ============================================================

GLuint framebuffer = 0;
GLuint colorTexture = 0;

int fboWidth = 0;
int fboHeight = 0;

bool createFramebuffer(int width, int height)
{
    if (width <= 0 || height <= 0)
        return false;

    if (framebuffer != 0)
    {
        glDeleteFramebuffers(1, &framebuffer);
        glDeleteTextures(1, &colorTexture);

        framebuffer = 0;
        colorTexture = 0;
    }

    fboWidth = width;
    fboHeight = height;

    glGenFramebuffers(1, &framebuffer);

    glBindFramebuffer(
        GL_FRAMEBUFFER,
        framebuffer
    );

    glGenTextures(1, &colorTexture);

    glBindTexture(
        GL_TEXTURE_2D,
        colorTexture
    );

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        width,
        height,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        NULL
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MIN_FILTER,
        GL_NEAREST
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_MAG_FILTER,
        GL_NEAREST
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_S,
        GL_CLAMP_TO_EDGE
    );

    glTexParameteri(
        GL_TEXTURE_2D,
        GL_TEXTURE_WRAP_T,
        GL_CLAMP_TO_EDGE
    );

    glFramebufferTexture2D(
        GL_FRAMEBUFFER,
        GL_COLOR_ATTACHMENT0,
        GL_TEXTURE_2D,
        colorTexture,
        0
    );

    GLenum attachments[1] =
    {
        GL_COLOR_ATTACHMENT0
    };

    glDrawBuffers(1, attachments);

    GLenum status = glCheckFramebufferStatus(
        GL_FRAMEBUFFER
    );

    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        cout << "Framebuffer incomplete: "
            << status
            << endl;

        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        return false;
    }

    glBindFramebuffer(
        GL_FRAMEBUFFER,
        0
    );

    return true;
}

// ============================================================
// GLFW callbacks
// ============================================================

void framebufferSizeCallback(
    GLFWwindow* window,
    int width,
    int height
)
{
    screenWidth = width;
    screenHeight = height;

    glViewport(0, 0, width, height);

    if (width > 0 && height > 0)
        createFramebuffer(width, height);
}

void mouseCallback(
    GLFWwindow* window,
    double xpos,
    double ypos
)
{
    camera.processMouse(xpos, ypos);
}

// ============================================================
// Main
// ============================================================

int main()
{
    if (!glfwInit())
    {
        cout << "Failed to initialize GLFW." << endl;
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(
        1280,
        720,
        "3D Heart - Lambert Lighting",
        NULL,
        NULL
    );

    if (!window)
    {
        cout << "Failed to create window." << endl;
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);

    glfwSetFramebufferSizeCallback(
        window,
        framebufferSizeCallback
    );

    glfwSetCursorPosCallback(
        window,
        mouseCallback
    );

    glfwSetInputMode(
        window,
        GLFW_CURSOR,
        GLFW_CURSOR_DISABLED
    );

    if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress))
    {
        cout << "Failed to initialize GLAD." << endl;
        glfwTerminate();
        return -1;
    }

    cout << "OpenGL: "
        << glGetString(GL_VERSION)
        << endl;

    GLuint heartProgram = createProgram(
        vertexShaderSource,
        heartFragmentShader
    );

    GLuint postProgram = createProgram(
        vertexShaderSource,
        postFragmentShader
    );

    GLuint VAO;

    glGenVertexArrays(1, &VAO);
    glBindVertexArray(VAO);

    if (!createFramebuffer(screenWidth, screenHeight))
    {
        cout << "Failed to create framebuffer." << endl;
        glfwTerminate();
        return -1;
    }

    glDisable(GL_DEPTH_TEST);

    // --------------------------------------------------------
    // Lighting settings
    // --------------------------------------------------------

    Vec3 lightDirection = normalize(
        Vec3(-0.5f, 0.8f, 0.6f)
    );

    Vec3 lightColor(
        1.0f,
        1.0f,
        1.0f
    );

    // Blue ambient light.
    Vec3 ambientColor(
        1.0f,
        1.0f,
        1.0f
    );

    float ambientStrength = 0.1f;

    // --------------------------------------------------------
    // Main loop
    // --------------------------------------------------------

    float lastTime = float(glfwGetTime());

    while (!glfwWindowShouldClose(window))
    {
        float currentTime = float(glfwGetTime());

        float deltaTime = currentTime - lastTime;

        lastTime = currentTime;

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, true);

        camera.processKeyboard(window, deltaTime);

        if (
            screenWidth <= 0 ||
            screenHeight <= 0 ||
            framebuffer == 0
            )
        {
            glfwPollEvents();
            continue;
        }

        Vec3 forward = camera.getForward();
        Vec3 right = camera.getRight();
        Vec3 up = camera.getUp();

        float tanHalfFov = tan(
            45.0f * PI / 360.0f
        );

        // ====================================================
        // PASS 1: Heart rendering
        // ====================================================

        glBindFramebuffer(
            GL_FRAMEBUFFER,
            framebuffer
        );

        glViewport(
            0,
            0,
            fboWidth,
            fboHeight
        );

        glClearColor(
            0.05f,
            0.25f,
            0.65f,
            1.0f
        );

        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(heartProgram);

        glUniform3f(
            glGetUniformLocation(heartProgram, "uCameraPos"),
            camera.position.x,
            camera.position.y,
            camera.position.z
        );

        glUniform3f(
            glGetUniformLocation(heartProgram, "uCameraForward"),
            forward.x,
            forward.y,
            forward.z
        );

        glUniform3f(
            glGetUniformLocation(heartProgram, "uCameraRight"),
            right.x,
            right.y,
            right.z
        );

        glUniform3f(
            glGetUniformLocation(heartProgram, "uCameraUp"),
            up.x,
            up.y,
            up.z
        );

        glUniform2f(
            glGetUniformLocation(heartProgram, "uResolution"),
            float(fboWidth),
            float(fboHeight)
        );

        glUniform1f(
            glGetUniformLocation(heartProgram, "uTanHalfFov"),
            tanHalfFov
        );

        glUniform3f(
            glGetUniformLocation(heartProgram, "uLightDirection"),
            lightDirection.x,
            lightDirection.y,
            lightDirection.z
        );

        glUniform3f(
            glGetUniformLocation(heartProgram, "uLightColor"),
            lightColor.x,
            lightColor.y,
            lightColor.z
        );

        glUniform3f(
            glGetUniformLocation(heartProgram, "uAmbientColor"),
            ambientColor.x,
            ambientColor.y,
            ambientColor.z
        );

        glUniform1f(
            glGetUniformLocation(heartProgram, "uAmbientStrength"),
            ambientStrength
        );

        glBindVertexArray(VAO);

        glDrawArrays(
            GL_TRIANGLES,
            0,
            3
        );

        // ====================================================
        // PASS 2: Brightness outline
        // ====================================================

        glBindFramebuffer(
            GL_FRAMEBUFFER,
            0
        );

        glViewport(
            0,
            0,
            screenWidth,
            screenHeight
        );

        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(postProgram);

        glActiveTexture(GL_TEXTURE0);

        glBindTexture(
            GL_TEXTURE_2D,
            colorTexture
        );

        glUniform1i(
            glGetUniformLocation(postProgram, "uColorTexture"),
            0
        );

        glUniform2f(
            glGetUniformLocation(postProgram, "uResolution"),
            float(screenWidth),
            float(screenHeight)
        );

        glUniform1f(
            glGetUniformLocation(postProgram, "uBrightnessThreshold"),
            0.08f
        );

        glUniform3f(
            glGetUniformLocation(postProgram, "uOutlineColor"),
            0.0f,
            0.0f,
            0.0f
        );

        glBindVertexArray(VAO);

        glDrawArrays(
            GL_TRIANGLES,
            0,
            3
        );

        glfwSwapBuffers(window);

        glfwPollEvents();
    }

    // --------------------------------------------------------
    // Cleanup
    // --------------------------------------------------------

    glDeleteVertexArrays(1, &VAO);

    glDeleteProgram(heartProgram);
    glDeleteProgram(postProgram);

    if (framebuffer != 0)
        glDeleteFramebuffers(1, &framebuffer);

    if (colorTexture != 0)
        glDeleteTextures(1, &colorTexture);

    glfwTerminate();

    return 0;
}