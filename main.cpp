#if defined (__APPLE__)
    #define GLFW_INCLUDE_GLCOREARB
    #define GL_SILENCE_DEPRECATION
#else
    #define GLEW_STATIC
    #include <GL/glew.h>
#endif

#include <GLFW/glfw3.h>

#include <glm/glm.hpp> //core glm functionality
#include <glm/gtc/matrix_transform.hpp> //glm extension for generating common transformation matrices
#include <glm/gtc/matrix_inverse.hpp> //glm extension for computing inverse matrices
#include <glm/gtc/type_ptr.hpp> //glm extension for accessing the internal data structure of glm types

#include "SkyBox.hpp"
#include "Window.h"
#include "Shader.hpp"
#include "Camera.hpp"
#include "Model3D.hpp"

#include <iostream>

// window
gps::Window myWindow;
constexpr float NEAR = 0.1f, FAR = 400.0f;
// matrices
glm::mat4 model;
glm::mat4 view;
glm::mat4 projection;
glm::mat3 normalMatrix;

// light parameters
glm::vec3 lightDir, lightColor;
constexpr int NR_POINT_LIGHTS = 16;
glm::vec3 pointLights[NR_POINT_LIGHTS] = {
	glm::vec3( 22.5f, 0.7f,   4.5f),
	glm::vec3(-13.5f, 0.7f,   4.5f),
	glm::vec3(  4.5f, 0.7f,  13.5f),
	glm::vec3( -4.5f, 0.7f,  14.5f),
	glm::vec3( 30.0f, 30.0f,  30.0f),
	glm::vec3(-30.0f, 30.0f,  30.0f),
	glm::vec3( 30.0f, 30.0f, -30.0f),
	glm::vec3(-30.0f, 30.0f, -30.0f),
	glm::vec3( -5.0f, 0.7f, -22.0f),
	glm::vec3(  5.0f, 0.7f, -14.0f),
	glm::vec3( -5.0f, 0.7f,  22.0f),
	glm::vec3(  5.0f, 0.7f,  22.0f),
	glm::vec3(-14.0f, 0.7f,  -5.0f),
	glm::vec3(-22.0f, 0.7f,   5.0f),
	glm::vec3( 14.0f, 0.7f,   5.0f),
	glm::vec3( 22.0f, 0.7f,  -5.0f),
};
glm::vec3 pointLightColor(3.0f, 1.8f, 0.6f);
float sunAngle = 90.0f;
// shader uniform locations
GLint  viewLoc;
GLint  projectionLoc;
GLint  normalMatrixLoc;
GLint  lightDirLoc;
GLint  lightColorLoc;
GLint  flatShadingLoc;
GLuint shadowMapFBO;
GLuint depthMapTexture;

// framebuffer width and height (pixels)
int retina_width, retina_height;

// camera
gps::Camera myCamera(
    glm::vec3(0.0f, 0.0f,  0.0f),
				glm::vec3(0.0f, 0.0f, 10.0f),	// look towards the AT-ST
       glm::vec3(0.0f, 1.0f,  0.0f));
glm::mat4 presentationCameraMatrix;
constexpr GLfloat CAMERA_NORMAL_SPEED = 0.1f, CAMERA_SPRINT_SPEED = 0.3f;
GLfloat cameraSpeed = CAMERA_NORMAL_SPEED;
float pitch = 0.0f, yaw = 0.0f;
double lastX = 512.0f, lastY = 384.0f;	// initial mouse coordinates (center of the default window)
bool firstMouse = true,					// prevent mouse jumps at the start (when a and y delta are large)
	     moved  = false,			    // prevent updating the view matrix in the shader unless a movement occurred
         canFly = false,				// disable y-axis locking (enabled by default)
		 presenting = false;
GLboolean pressedKeys[1024];

// shadow map resolution (I have a large orthographic projection and to ensure shadows have a good quality => higher resolution)
constexpr unsigned int  SHADOW_WIDTH = 4096;  // 4096 | 8192 | 16384
constexpr unsigned int SHADOW_HEIGHT = 4096; // 4096 | 8192 | 16384

// shaders
gps::Shader mainShader;		// light, shadow, and fog
gps::Shader depthMapShader;
gps::Shader skyboxShader;

// skybox
static gps::SkyBox skybox;

// rendering settings
GLenum renderMode = GL_FILL;	// normal | wireframe | points
int flatShading = 0;			// disable/enable smooth surfaces

// 3D models
GLint texTilingLoc;		// how many times to repeat the texture (used mainly for ground)
gps::Model3D ground, arch, crate01, crate02, house01, house02, prop01, prop02, prop03, prop04, prop05, tent, tower01, tower02, vap, sandcrawler,
			 stardestroyer, tiefighter, falcon, r2d2, atstHead, atstLegsL, atstLegsR, atstFeetL, atstFeetR;
glm::mat4 groundModel;

std::vector<glm::mat4>  archInstances, crate01Instances, crate02Instances, house01Instances, house02Instances, prop01Instances,
						prop02Instances, prop03Instances, prop04Instances, prop05Instances, tentInstances, tower01Instances,
						tower02Instances, vapInstances, sandcrawlerInstances, sdInstances, tfInstances, mfInstances, r2d2Instance, atstInstances;

std::vector<glm::vec3> colliders;
constexpr float CAMERA_RADIUS = 0.5f;

void instantiateObjects();
bool cameraCollides();
// =====================================================================================================================
// ============================================ ANIMATION ==============================================================
// Instruction macros
#define ANIM_MOVE   0   // x/y/z movement (instruction followed by a vector containing displacement values)
#define ANIM_ROTATE 1   // x/y/z rotation (around object origin) (instruction followed by a vector containing rotation in degrees on the three axis)
#define ANIM_TURN   2	// z-axis translation and y-axis rotation (created specifically for animating the tie fighter formation)
#define ANIM_WAIT   3   // do nothing

// time between frames
float deltaTime = 0.0f;
float lastFrameTime = 0.0f;

// state of the animation
struct Animation {
	glm::mat4* matrix;       // pointer to the current model matrix of the animated instance
	glm::mat4 startMatrix;   // initial instance matrix (no operations performed on this)
	int step = 0;            // what animate() function call is executed
	float timer = 0.0f;      // how much time elapsed in the current animation step
};

Animation r2d2Anim, formationAnim, atstAnim, presentationCameraAnim; // For the 3 tie fighter formation animation, we animate the leader (center tie fighter) and

glm::mat4 formationMatrix;    // the leader matrix
glm::mat4 tieOffset[3];       // TIE offsets relative to the leader

// AT-ST animation parameters
float atstSwing = 0.0f;               // current hip angle (degrees)
const float ATST_HIP_Y =  4.25f;      // hip pivot, from the model
const float ATST_HIP_Z = -1.92f;
const float ATST_SWING = 15.00f;      // max leg swing (degrees)

void setupAnimation(Animation& anim, glm::mat4& instanceMatrix) {
	anim.matrix = &instanceMatrix;
	anim.startMatrix = instanceMatrix;
	anim.step = 0;
	anim.timer = 0.0f;
}

// puts the object back where it started and begins the sequence again
void restartAnimation(Animation& anim) {
	*anim.matrix = anim.startMatrix;
	anim.step = 0;
	anim.timer = 0.0f;
}

void initAnimations() {
	setupAnimation(r2d2Anim, r2d2Instance[0]);
	formationMatrix = tfInstances[1];   // the middle TIE is the leader
	for (int i = 0; i < 3; i++) {
		tieOffset[i] = glm::inverse(formationMatrix) * tfInstances[i];
	}
	setupAnimation(formationAnim, formationMatrix);
	setupAnimation(atstAnim, atstInstances[0]);
}

void animate(Animation& anim, int instruction, glm::vec3 values, float duration) {
	float dt = deltaTime;
	// guard to ensure the timer doesn't pass the duration of animation step
	if (anim.timer + dt > duration) {
		dt = duration - anim.timer;
	}
	float fraction = dt / duration;

	glm::mat4& m = *anim.matrix;

	if (instruction == ANIM_MOVE) {
		m = glm::translate(m, values * fraction);
	}
	else if (instruction == ANIM_ROTATE) {
		m = glm::rotate(m, glm::radians(values.x * fraction), glm::vec3(1.0f, 0.0f, 0.0f));
		m = glm::rotate(m, glm::radians(values.y * fraction), glm::vec3(0.0f, 1.0f, 0.0f));
		m = glm::rotate(m, glm::radians(values.z * fraction), glm::vec3(0.0f, 0.0f, 1.0f));
	} else if (instruction == ANIM_TURN) {
		// a little forward and a little rotation every frame = a curve
		m = glm::translate(m, glm::vec3(0.0f, 0.0f, values.z * fraction));
		m = glm::rotate(m, glm::radians(values.y * fraction), glm::vec3(0.0f, 1.0f, 0.0f));
	}

	anim.timer += dt;
	if (anim.timer >= duration) {
		anim.timer = 0.0f;
		anim.step++;
	}
}

void atstMatrices(glm::mat4& body, glm::mat4& legL, glm::mat4& legR) {
	// lower the body when the legs spread, so the planted foot stays on the ground
	float drop = -ATST_HIP_Y * (1.0f - cos(glm::radians(atstSwing)));
	body = glm::translate(atstInstances[0], glm::vec3(0.0f, drop, 0.0f));

	glm::vec3 hip(0.0f, ATST_HIP_Y, ATST_HIP_Z);
	glm::mat4 toHip = glm::translate(body, hip);
	glm::mat4 back  = glm::translate(glm::mat4(1.0f), -hip);
	legL = toHip * glm::rotate(glm::mat4(1.0f), glm::radians( atstSwing), glm::vec3(1, 0, 0)) * back;
	legR = toHip * glm::rotate(glm::mat4(1.0f), glm::radians(-atstSwing), glm::vec3(1, 0, 0)) * back;
}

void animateR2D2() {
	switch (r2d2Anim.step) {
		case 0:  animate(r2d2Anim, ANIM_MOVE,   glm::vec3(0.0f,  0.0f, 3.0f),2.0f); break;
		case 1:  animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, 90.0f, 0.0f),1.0f); break;
		case 2:  animate(r2d2Anim, ANIM_MOVE,   glm::vec3(0.0f,  0.0f, 3.0f),2.0f); break;
		case 3:  animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, 90.0f, 0.0f),1.0f); break;
		case 4:  animate(r2d2Anim, ANIM_MOVE,   glm::vec3(0.0f,  0.0f, 3.0f),2.0f); break;
		case 5:  animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, 90.0f, 0.0f),1.0f); break;
		case 6:  animate(r2d2Anim, ANIM_MOVE,   glm::vec3(0.0f,  0.0f, 3.0f),2.0f); break;
		case 7:  animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, 90.0f, 0.0f),1.0f); break;
		case 8:  animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, 30.0f, 0.0f),0.5f); break;
		case 9:  animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f,-60.0f, 0.0f),1.0f); break;
		case 10: animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, 30.0f, 0.0f),0.5f); break;
		case 11: animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f,360.0f, 0.0f),1.5f); break;
		case 12: animate(r2d2Anim, ANIM_WAIT,   glm::vec3(0.0f,  0.0f, 0.0f),1.0f); break;
		default: restartAnimation(r2d2Anim); break;
	}
}

// the formation flies back and forth along z-axis
void animateFormation() {
	switch (formationAnim.step) {
		case 0: animate(formationAnim, ANIM_MOVE, glm::vec3(0.0f,  -6.0f, -1.0f *  800.0f), 5.0f); break;
		case 1: animate(formationAnim, ANIM_TURN, glm::vec3(0.0f, 180.0f, -1.0f *  110.0f), 0.5f); break;
		case 2: animate(formationAnim, ANIM_MOVE, glm::vec3(0.0f,   6.0f, -1.0f * 1600.0f),10.0f); break;
		case 3: animate(formationAnim, ANIM_TURN, glm::vec3(0.0f, 180.0f, -1.0f *  110.0f), 0.5f); break;
		case 4: animate(formationAnim, ANIM_MOVE, glm::vec3(0.0f,   0.0f, -1.0f *  800.0f), 5.0f); break;
		default: restartAnimation(formationAnim); break;
	}
}

void animateCamera() {
	switch (presentationCameraAnim.step) {
		case 0:  animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(-10.0f,0.0f,0.0f),2.0f); break;
		case 1:  animate(presentationCameraAnim, ANIM_WAIT,   glm::vec3(0.0f),            4.0f); break;
		case 2:  animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(10.0f, 0.0f,0.0f),2.0f); break;

		case 3:  animate(presentationCameraAnim, ANIM_MOVE,   glm::vec3(  0.0f,   0.0f,   -40.0f), 5.0f); break;
		case 4:  animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  0.0f, -7.0f,   0.0f), 1.0f); break;
		case 5:  animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  7.0f,   0.0f,   0.0f), 1.0f); break;
		case 6:  animate(presentationCameraAnim, ANIM_WAIT,   glm::vec3(0.0f),                   4.0f); break;
		case 7: animate(presentationCameraAnim,  ANIM_ROTATE, glm::vec3( -7.0f,   0.0f,   0.0f), 1.0f); break;
		case 8:  animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  0.0f,   7.0f,   0.0f), 1.0f); break;

		case 9:  animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  0.0f, 180.0f,   0.0f), 2.0f); break;
		case 10: animate(presentationCameraAnim, ANIM_MOVE,   glm::vec3(  0.0f,   0.0f, -34.0f), 5.0f); break;

		case 11: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  0.0f, -90.0f,   0.0f), 1.5f); break;
		case 12: animate(presentationCameraAnim, ANIM_MOVE,   glm::vec3(  0.0f,   0.0f, -29.0f), 5.0f); break;
		case 13: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  15.0f,   0.0f,   0.0f), 1.0f); break;
		case 14: animate(presentationCameraAnim, ANIM_WAIT,   glm::vec3(0.0f),                   3.0f); break;
		case 15: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3( -15.0f,   0.0f,   0.0f), 1.0f); break;
		case 16: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  0.0f, 180.0f,   0.0f), 2.0f); break;
		case 17: animate(presentationCameraAnim, ANIM_MOVE,   glm::vec3(  0.0f,   0.0f, -29.0f), 5.0f); break;

		case 18: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  0.0f, -90.0f,   0.0f), 1.5f); break;
		case 19: animate(presentationCameraAnim, ANIM_MOVE,   glm::vec3(  0.0f,   0.0f, -34.0f), 5.0f); break;
		case 20: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  0.0f,  40.0f,   0.0f), 1.5f); break;
		case 21: animate(presentationCameraAnim, ANIM_WAIT,   glm::vec3(0.0f),                   3.0f); break;
		case 22: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  0.0f, 140.0f,   0.0f), 1.5f); break;
		case 23: animate(presentationCameraAnim, ANIM_MOVE,   glm::vec3(  0.0f,   0.0f, -35.0f), 5.0f); break;

		case 24: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  0.0f, -90.0f,   0.0f), 1.5f); break;
		case 25: animate(presentationCameraAnim, ANIM_MOVE,   glm::vec3(  0.0f,   0.0f, -34.0f), 5.0f); break;
		case 26: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  0.0f,   -4.0f,   0.0f), 0.5f); break;
		case 27: animate(presentationCameraAnim, ANIM_WAIT,   glm::vec3(0.0f),                   3.0f); break;
		case 28: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  0.0f,   12.0f,   0.0f), 1.0f); break;
		case 29: animate(presentationCameraAnim, ANIM_WAIT,   glm::vec3(0.0f),                   3.0f); break;
		case 30: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(0.0f,   -8.0f,   0.0f), 0.5f); break;
		case 31: animate(presentationCameraAnim, ANIM_WAIT,   glm::vec3(0.0f),                   2.0f); break;
		case 32: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  0.0f, 180.0f,   0.0f), 2.0f); break;
		case 33: animate(presentationCameraAnim, ANIM_MOVE,   glm::vec3(  0.0f,   0.0f, -34.0f), 5.0f); break;

		case 34: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3(  0.0f, -94.0f,   0.0f), 1.5f); break;
		case 35: animate(presentationCameraAnim, ANIM_ROTATE, glm::vec3( 44.0f,   0.0f,   0.0f), 2.0f); break;
		case 36: animate(presentationCameraAnim, ANIM_WAIT,   glm::vec3(0.0f),                   3.0f); break;
		default: presenting = false; break;
	}
}

void animateATST() {
	const int       STEPS = 6;
	const float    STRIDE = 2.2f;
	const float STEP_TIME = 0.8f;

	int s = atstAnim.step;
	int walkStep = -1;
	if (s < STEPS) walkStep = s;
	else if (s > STEPS && s < 2 * STEPS + 1) walkStep = s - STEPS - 1;

	if (walkStep >= 0) {
		float t = walkStep * STEP_TIME + atstAnim.timer;
		atstSwing = ATST_SWING * sin(3.14159f * t / STEP_TIME);
		animate(atstAnim, ANIM_MOVE, glm::vec3(0.0f, 0.0f, STRIDE), STEP_TIME);
	}
	else if (s == STEPS || s == 2 * STEPS + 1) {
		atstSwing = 0.0f;   // legs together while turning
		animate(atstAnim, ANIM_ROTATE, glm::vec3(0.0f, 180.0f, 0.0f), 2.0f);
	}
	else {
		restartAnimation(atstAnim);
	}
}

void updateAnimations() {
	animateR2D2();
	animateFormation();
	for (int i = 0; i < 3; i++) {
		tfInstances[i] = formationMatrix * tieOffset[i];   // each TIE follows the leader
	}
	animateATST();
	if (presenting) animateCamera();
}

// =====================================================================================================================
// =====================================================================================================================

GLenum glCheckError_(const char *file, int line) {
	GLenum errorCode;
	while ((errorCode = glGetError()) != GL_NO_ERROR) {
		std::string error;
		switch (errorCode) {
            case GL_INVALID_ENUM:
                error = "INVALID_ENUM";
                break;
            case GL_INVALID_VALUE:
                error = "INVALID_VALUE";
                break;
            case GL_INVALID_OPERATION:
                error = "INVALID_OPERATION";
                break;
            case GL_OUT_OF_MEMORY:
                error = "OUT_OF_MEMORY";
                break;
            case GL_INVALID_FRAMEBUFFER_OPERATION:
                error = "INVALID_FRAMEBUFFER_OPERATION";
                break;
        }
		std::cout << error << " | " << file << " (" << line << ")" << std::endl;
	}
	return errorCode;
}
#define glCheckError() glCheckError_(__FILE__, __LINE__)

void windowResizeCallback(GLFWwindow* window, int width, int height) {
	fprintf(stdout, "Window resized! New width: %d , and height: %d\n", width, height);

	glfwGetFramebufferSize(window, &retina_width, &retina_height);
	glViewport(0, 0, retina_width, retina_height);

	projection = glm::perspective(glm::radians(45.0f),
								  (float)retina_width / (float)retina_height,
								  NEAR, FAR);
	mainShader.useShaderProgram();
	glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));
}

void keyboardCallback(GLFWwindow* window, int key, int scancode, int action, int mode) {
	if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GL_TRUE);
    }

	if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS) {
            pressedKeys[key] = true;
        } else if (action == GLFW_RELEASE) {
            pressedKeys[key] = false;
        }
	}

	if (key == GLFW_KEY_LEFT_SHIFT) {
		if (action == GLFW_PRESS)   cameraSpeed = CAMERA_SPRINT_SPEED;
		if (action == GLFW_RELEASE) cameraSpeed = CAMERA_NORMAL_SPEED;
	}
	if (key == GLFW_KEY_1 && action == GLFW_PRESS) renderMode = GL_FILL;
	if (key == GLFW_KEY_2 && action == GLFW_PRESS) renderMode = GL_LINE;
	if (key == GLFW_KEY_3 && action == GLFW_PRESS) renderMode = GL_POINT;
	if (key == GLFW_KEY_4 && action == GLFW_PRESS) flatShading = 0;
	if (key == GLFW_KEY_5 && action == GLFW_PRESS) flatShading = 1;
	if (key == GLFW_KEY_F && action == GLFW_PRESS) canFly = !canFly;
	if (key == GLFW_KEY_C && action == GLFW_PRESS) {
		presenting = !presenting;
		if (presenting) {
			presentationCameraMatrix = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 1.0f, -7.0f));
			presentationCameraMatrix = glm::rotate(presentationCameraMatrix, glm::radians(180.0f), glm::vec3(0.0f, 1.0f, 0.0f));
			setupAnimation(presentationCameraAnim, presentationCameraMatrix);
		}
	}
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
	if (firstMouse) {
		lastX = xpos;
		lastY = ypos;
		firstMouse = false;
	}
	float xdelta = lastX - xpos;
	float ydelta = lastY - ypos;
	lastX = xpos;
	lastY = ypos;

	const float sensitivity = 0.003f;
	yaw   += xdelta * sensitivity;
	pitch += ydelta * sensitivity;

	// prevent gimbal lock
	if (pitch > 1.57f) pitch = 1.569f;
	else if (pitch < -1.57f) pitch = -1.569f;

	moved = true;
}

void updateSun() {
	if (pressedKeys[GLFW_KEY_N]) sunAngle -= 30.0f * deltaTime;
	if (pressedKeys[GLFW_KEY_M]) sunAngle += 30.0f * deltaTime;
	if (sunAngle >= 360.0f || sunAngle <= -360.0f) sunAngle = 0.0f;

	float a = glm::radians(sunAngle);
	lightDir = glm::vec3(cos(a), sin(a), 0.0f);

	float dayFactor = glm::max(sinf(a), 0.01f);
	lightColor = glm::vec3(1.0f, 0.91f, 0.722f) * dayFactor;

	mainShader.useShaderProgram();
	glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));
	glUniform1f(glGetUniformLocation(mainShader.shaderProgram, "dayFactor"), dayFactor);

	skyboxShader.useShaderProgram();
	glUniform1f(glGetUniformLocation(skyboxShader.shaderProgram, "dayFactor"), dayFactor);
}

void processMovement() {
	if (presenting) {
		pitch = 0.0f;
		yaw = 0.0f;
		return;
	}

	if (pressedKeys[GLFW_KEY_W]) {
		myCamera.move(gps::MOVE_FORWARD, cameraSpeed, canFly);
		if (!canFly && cameraCollides()) myCamera.move(gps::MOVE_BACKWARD, cameraSpeed, canFly);
		moved = true;
	}
	if (pressedKeys[GLFW_KEY_S]) {
		myCamera.move(gps::MOVE_BACKWARD, cameraSpeed, canFly);
		if (!canFly && cameraCollides()) myCamera.move(gps::MOVE_FORWARD, cameraSpeed, canFly);
		moved = true;
	}
	if (pressedKeys[GLFW_KEY_A]) {
		myCamera.move(gps::MOVE_LEFT, cameraSpeed, canFly);
		if (!canFly && cameraCollides()) myCamera.move(gps::MOVE_RIGHT, cameraSpeed, canFly);
		moved = true;
	}
	if (pressedKeys[GLFW_KEY_D]) {
		myCamera.move(gps::MOVE_RIGHT, cameraSpeed, canFly);
		if (!canFly && cameraCollides()) myCamera.move(gps::MOVE_LEFT, cameraSpeed, canFly);
		moved = true;
	}

	// WASD or camera movement occurred => update camera (if rotation occurred) and view matrix in shaders
	if (moved) {
		if (pitch != 0.0f || yaw != 0.0f) {
			myCamera.rotate(pitch, yaw);
			pitch = 0.0f;
			yaw   = 0.0f;
		}
		view = myCamera.getViewMatrix();
		mainShader.useShaderProgram();
		glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
		moved = false;
	}

	// Millennium Falcon controls
	const float falconSpeed = 15.0f;
	const float falconRotSpeed = 60.0f;
	glm::mat4& falcon = mfInstances[0];

	// move MF (arrow keys)
	glm::vec3 falconMove(0.0f);
	if (pressedKeys[GLFW_KEY_UP])    falconMove.z -= 1.0f;
	if (pressedKeys[GLFW_KEY_DOWN])  falconMove.z += 1.0f;
	if (pressedKeys[GLFW_KEY_LEFT])  falconMove.x -= 1.0f;
	if (pressedKeys[GLFW_KEY_RIGHT]) falconMove.x += 1.0f;
	if (falconMove != glm::vec3(0.0f)) {
		falcon = glm::translate(glm::mat4(1.0f), falconMove * falconSpeed * deltaTime) * falcon;
	}

	// rotate MF (around its own y-axis)
	if (pressedKeys[GLFW_KEY_Q]) {
		falcon = glm::rotate(falcon, glm::radians( falconRotSpeed * deltaTime), glm::vec3(0.0f, 1.0f, 0.0f));
	}
	if (pressedKeys[GLFW_KEY_E]) {
		falcon = glm::rotate(falcon, glm::radians(-falconRotSpeed * deltaTime), glm::vec3(0.0f, 1.0f, 0.0f));
	}
}

void initOpenGLWindow() {
    myWindow.Create(1024, 768, "OpenGL Project Core");

	// lock cursor inside window
	glfwSetInputMode(myWindow.getWindow(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);

	glfwGetFramebufferSize(myWindow.getWindow(), &retina_width, &retina_height);
}

void setWindowCallbacks() {
	glfwSetWindowSizeCallback(myWindow.getWindow(), windowResizeCallback);
    glfwSetKeyCallback(myWindow.getWindow(), keyboardCallback);
    glfwSetCursorPosCallback(myWindow.getWindow(), mouseCallback);
}

void initOpenGLState() {
	glClearColor(0.7f, 0.7f, 0.7f, 1.0f);
	glViewport(0, 0, retina_width, retina_height);
    glEnable(GL_FRAMEBUFFER_SRGB);
	glEnable(GL_DEPTH_TEST); // enable depth-testing
	glDepthFunc(GL_LESS); // depth-testing interprets a smaller value as "closer"
	// glEnable(GL_CULL_FACE); // cull face
	glCullFace(GL_BACK); // cull back face
	glFrontFace(GL_CCW); // GL_CCW for counter clock-wise
}

void initModels() {
	ground.LoadModel("objects/ground/ground.obj");
	arch.LoadModel("objects/arch/arch.obj");
	crate01.LoadModel("objects/crate01/crate.obj");
	crate02.LoadModel("objects/crate02/crate.obj");
	house01.LoadModel("objects/house01/house.obj");
	house02.LoadModel("objects/house02/house.obj");
	prop01.LoadModel("objects/prop01/prop.obj");
	prop02.LoadModel("objects/prop02/prop.obj");
	prop03.LoadModel("objects/prop03/prop.obj");
	prop04.LoadModel("objects/prop04/prop.obj");
	prop05.LoadModel("objects/prop05/prop.obj");
	tent.LoadModel("objects/tent/tent.obj");
	tower01.LoadModel("objects/tower01/tower01.obj");
	tower02.LoadModel("objects/tower02/tower02.obj");
	vap.LoadModel("objects/vap/vap.obj");
	sandcrawler.LoadModel("objects/sandcrawler/sandcrawler.obj");
	stardestroyer.LoadModel("objects/stardestroyer/stardestroyer.obj");
	tiefighter.LoadModel("objects/tiefighter/imp_fly_tiefighter.obj");
	falcon.LoadModel("objects/falcon/falcon.obj");
	r2d2.LoadModel("objects/r2d2/r2d2.obj");
	atstHead.LoadModel("objects/atst/atst-head.obj");
	atstLegsL.LoadModel("objects/atst/atst-legs-left.obj");
	atstLegsR.LoadModel("objects/atst/atst-legs-right.obj");
	atstFeetL.LoadModel("objects/atst/atst-feet-left.obj");
	atstFeetR.LoadModel("objects/atst/atst-feet-right.obj");
}

void initShaders() {
	mainShader.loadShader(
         "shaders/basic.vert",
        "shaders/basic.frag");

	skyboxShader.loadShader(
		 "shaders/skyboxShader.vert",
		"shaders/skyboxShader.frag");

	depthMapShader.loadShader(
		 "shaders/depthMap.vert",
		"shaders/depthMap.frag");
}

void initSkybox() {
	std::vector<const GLchar*> faces;
	faces.push_back("skybox/px.jpg");
	faces.push_back("skybox/nx.jpg");
	faces.push_back("skybox/py.jpg");
	faces.push_back("skybox/ny.jpg");
	faces.push_back("skybox/nz.jpg");
	faces.push_back("skybox/pz.jpg");
	skybox.Load(faces);
}

// return the model matrix of an object with location = pos, internal rotation = rotationDeg, and scaling = scale
glm::mat4 placeObject(glm::vec3 pos, float rotationDeg = 0.0f, glm::vec3 scale = glm::vec3(1.0f)) {
	glm::mat4 m = glm::translate(glm::mat4(1.0f), pos);
	m = glm::rotate(m, glm::radians(rotationDeg), glm::vec3(0.0f, 1.0f, 0.0f));
	m = glm::scale(m, scale);
	return m;
}

void initUniforms() {
	mainShader.useShaderProgram();

	// get view matrix for current camera and send view matrix to shader
	view = myCamera.getViewMatrix();
	viewLoc = glGetUniformLocation(mainShader.shaderProgram, "view");
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    // get normal matrix location in the shader
	normalMatrixLoc = glGetUniformLocation(mainShader.shaderProgram, "normalMatrix");

	// create projection matrix and send projection matrix to shader
	projection = glm::perspective(glm::radians(45.0f),
                               (float)retina_width / (float) retina_height,
									  NEAR, FAR);
	projectionLoc = glGetUniformLocation(mainShader.shaderProgram, "projection");
	glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

	// set point lights
	glUniform3fv(glGetUniformLocation(mainShader.shaderProgram, "pointLightPos"),NR_POINT_LIGHTS, glm::value_ptr(pointLights[0]));
	glUniform3fv(glGetUniformLocation(mainShader.shaderProgram, "pointLightColor"), 1, glm::value_ptr(pointLightColor));

	//set the light direction (direction towards the light) and send light dir to shader
	lightDir = glm::vec3(0.0f, 1.0f, 1.0f);
	lightDirLoc = glGetUniformLocation(mainShader.shaderProgram, "lightDir");
	glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));

	// set dir light color and send to shader
	lightColor = glm::vec3(1.0f, 0.91f, 0.722f); //orange-ish light
	lightColorLoc = glGetUniformLocation(mainShader.shaderProgram, "lightColor");
	glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));

	texTilingLoc   = glGetUniformLocation(mainShader.shaderProgram, "texTiling");
	flatShadingLoc = glGetUniformLocation(mainShader.shaderProgram, "flatShading");

	// instantiate objects
	instantiateObjects();
}

void initFBO() {
	glGenFramebuffers(1, &shadowMapFBO);

	// create depth texture for FBO
	glGenTextures(1, &depthMapTexture);
	glBindTexture(GL_TEXTURE_2D, depthMapTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT,
					SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	float borderColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
	glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);

	// attach the texture to the FBO
	glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
	glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMapTexture,
	0);
	glDrawBuffer(GL_NONE);
	glReadBuffer(GL_NONE);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

glm::mat4 computeLightSpaceTrMatrix() {
	glm::vec3 camPos = glm::vec3(glm::inverse(view)[3]);
	glm::mat4 lightView = glm::lookAt(camPos + lightDir * 100.0f, camPos, glm::vec3(0.0f, 1.0f, 0.0f));
	const GLfloat near_plane = 5.0f, far_plane = 200.0f;
	glm::mat4 lightProjection = glm::ortho(-40.0f, 40.0f, -45.0f, 55.0f, near_plane, far_plane);
	glm::mat4 lightSpaceTrMatrix = lightProjection * lightView;
	return lightSpaceTrMatrix;
}

void renderObject(gps::Shader& shader, gps::Model3D& object, const glm::mat4& modelMatrix, float texTiling = 1.0f, bool depthPass = false) {
	shader.useShaderProgram();

	glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelMatrix));

	// do not send texTiling or normal matrix in depth shader
	if (!depthPass) {
		glUniform1f(texTilingLoc, texTiling);
		glm::mat3 normalMatrix = glm::mat3(glm::inverseTranspose(view * modelMatrix));
		glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));
	}

	object.Draw(shader);
}

void renderObjects(gps::Shader& shader, bool depthPass) {
	renderObject(shader, ground, groundModel, 20.0f, depthPass);
	for (const glm::mat4& houseMatrix : house01Instances) renderObject(shader, house01, houseMatrix, 1.0f, depthPass);
	for (const glm::mat4& houseMatrix : house02Instances) renderObject(shader, house02, houseMatrix, 1.0f, depthPass);
	for (const glm::mat4& m : archInstances)    renderObject(shader, arch,    m, 1.0f, depthPass);
	for (const glm::mat4& m : tower01Instances) renderObject(shader, tower01, m, 1.0f, depthPass);
	for (const glm::mat4& m : tower02Instances) renderObject(shader, tower02, m, 1.0f, depthPass);
	for (const glm::mat4& m : tentInstances)    renderObject(shader, tent,    m, 1.0f, depthPass);
	for (const glm::mat4& m : vapInstances)     renderObject(shader, vap,     m, 1.0f, depthPass);
	for (const glm::mat4& m : crate01Instances) renderObject(shader, crate01, m, 1.0f, depthPass);
	for (const glm::mat4& m : crate02Instances) renderObject(shader, crate02, m, 1.0f, depthPass);
	for (const glm::mat4& m : prop01Instances)  renderObject(shader, prop01,  m, 1.0f, depthPass);
	for (const glm::mat4& m : prop02Instances)  renderObject(shader, prop02,  m, 1.0f, depthPass);
	for (const glm::mat4& m : prop03Instances)  renderObject(shader, prop03,  m, 1.0f, depthPass);
	for (const glm::mat4& m : prop04Instances)  renderObject(shader, prop04,  m, 1.0f, depthPass);
	for (const glm::mat4& m : prop05Instances)  renderObject(shader, prop05,  m, 1.0f, depthPass);
	for (const glm::mat4& m : sandcrawlerInstances) renderObject(shader, sandcrawler,   m, 1.0f, depthPass);
	for (const glm::mat4& m : sdInstances)      renderObject(shader, stardestroyer, m, 1.0f, depthPass);
	for (const glm::mat4& m : tfInstances)      renderObject(shader, tiefighter,    m, 1.0f, depthPass);
	for (const glm::mat4& m : mfInstances)      renderObject(shader, falcon,        m, 1.0f, depthPass);
	for (const glm::mat4& m : r2d2Instance)     renderObject(shader, r2d2,          m, 1.0f, depthPass);

	glm::mat4 atstBody, atstL, atstR;
	atstMatrices(atstBody, atstL, atstR);
	renderObject(shader, atstHead,  atstBody, 1.0f, depthPass);
	renderObject(shader, atstLegsL, atstL,    1.0f, depthPass);
	renderObject(shader, atstFeetL, atstL,    1.0f, depthPass);
	renderObject(shader, atstLegsR, atstR,    1.0f, depthPass);
	renderObject(shader, atstFeetR, atstR,    1.0f, depthPass);
}

void addColliders(const std::vector<glm::mat4>& instances, float radius) {
	for (const glm::mat4& m : instances) {
		colliders.push_back(glm::vec3(m[3].x, m[3].z, radius));
	}
}

bool cameraCollides() {
	glm::vec3 pos = glm::vec3(glm::inverse(myCamera.getViewMatrix())[3]);
	for (const glm::vec3& c : colliders) {
		if (glm::distance(glm::vec2(pos.x, pos.z), glm::vec2(c.x, c.y)) < c.z + CAMERA_RADIUS) {
			return true;
		}
	}
	return false;
}

void renderScene() {
	if (presenting) view = glm::inverse(presentationCameraMatrix);
	else            view = myCamera.getViewMatrix();
	// depth map rendering
	depthMapShader.useShaderProgram();
	glUniformMatrix4fv(glGetUniformLocation(depthMapShader.shaderProgram, "lightSpaceTrMatrix"),
										1, GL_FALSE, glm::value_ptr(computeLightSpaceTrMatrix()));
	glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
	glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
	glClear(GL_DEPTH_BUFFER_BIT);
	renderObjects(depthMapShader, true);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);

	// main framebuffer rendering
	glPolygonMode(GL_FRONT_AND_BACK, renderMode);
	glViewport(0, 0, retina_width, retina_height);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	mainShader.useShaderProgram();

	glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
	glUniform1i(flatShadingLoc, flatShading);
	glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, depthMapTexture);
	glUniform1i(glGetUniformLocation(mainShader.shaderProgram, "shadowMap"), 3);
	glUniformMatrix4fv(glGetUniformLocation(mainShader.shaderProgram, "lightSpaceTrMatrix"),
										1, GL_FALSE, glm::value_ptr(computeLightSpaceTrMatrix()));

	renderObjects(mainShader, false);

	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	skybox.Draw(skyboxShader, view, projection);
}

void cleanup() {
    myWindow.Delete();
    //cleanup code for your own data
	house01Instances.clear();
	// TODO:
}

int main(int argc, const char * argv[]) {
    try {
        initOpenGLWindow();
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    initOpenGLState();
	initModels();
	initSkybox();
	initShaders();
	initUniforms();
	initFBO();
    setWindowCallbacks();
	initAnimations();


	glCheckError();
	// application loop
	while (!glfwWindowShouldClose(myWindow.getWindow())) {
		float currentFrameTime = (float) glfwGetTime();
		deltaTime = currentFrameTime - lastFrameTime;
		lastFrameTime = currentFrameTime;
		updateAnimations();

        processMovement();
		updateSun();
	    renderScene();

		glfwPollEvents();
		glfwSwapBuffers(myWindow.getWindow());

		glCheckError();
	}

	cleanup();

    return EXIT_SUCCESS;
}

void instantiateObjects() {
	const float GROUND_Y = -1.55f;
	const float CRATE_W = 0.65f;
	const float CRATE_H = 0.55f;

	// set ground position
	groundModel = placeObject(glm::vec3(0.0f, -1.5f, 0.0f), 0.0f, glm::vec3(10.0f, 1.0f, 10.0f));

	// special objects
	sandcrawlerInstances.push_back(placeObject(glm::vec3(65.0, GROUND_Y, 0), 125.0f, glm::vec3(1.0f)));
	atstInstances.push_back(placeObject(glm::vec3(-8.0f, GROUND_Y, 50.0f), 90.0f, glm::vec3(1.0f)));
	sdInstances.push_back(placeObject(glm::vec3(-20.0f, 72.0f, -13.0f), -45.0f, glm::vec3(0.04f)));
	sdInstances.push_back(placeObject(glm::vec3( 12.0f, 56.0f, 15.0f), -65.0f, glm::vec3(0.04f)));
	tfInstances.push_back(placeObject(glm::vec3(-15.0, 32, 7), 0.0f, glm::vec3(1.0f)));
	tfInstances.push_back(placeObject(glm::vec3(0.0, 37, 5), 0.0f, glm::vec3(1.0f)));
	tfInstances.push_back(placeObject(glm::vec3(15.0, 32, 5), 0.0f, glm::vec3(1.0f)));

	// landed tie fighters and millennium falcon
	tfInstances.push_back(placeObject(glm::vec3(-60.0, GROUND_Y, 0), -90.0f, glm::vec3(1.0f)));
	tfInstances.push_back(placeObject(glm::vec3(-50.0, GROUND_Y, 13), 68.0f, glm::vec3(1.0f)));
	tfInstances.push_back(placeObject(glm::vec3(-57.0, GROUND_Y, -10), -39.0f, glm::vec3(1.0f)));
	mfInstances.push_back(placeObject(glm::vec3(-20.0f, 2.0f, -60.0f), 73.0f, glm::vec3(0.5f)));
	// center square
	r2d2Instance.push_back(placeObject(glm::vec3(0.0f, GROUND_Y, 0.0f), 0.0f, glm::vec3(1.0f)));

	// arches
	archInstances.push_back(placeObject(glm::vec3(  0.0f, GROUND_Y, -30.0f),   0.0f, glm::vec3(1.0f)));
	archInstances.push_back(placeObject(glm::vec3(  0.0f, GROUND_Y,  30.0f),   0.0f, glm::vec3(1.0f)));
	archInstances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y,   0.0f), -90.0f, glm::vec3(1.0f)));
	archInstances.push_back(placeObject(glm::vec3( 30.0f, GROUND_Y,   0.0f),  90.0f, glm::vec3(1.0f)));

	// towers
	tower01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y-0.05f,  -30.0f),  180.0f, glm::vec3(1.0f)));
	tower01Instances.push_back(placeObject(glm::vec3( 30.0f, GROUND_Y-0.05f,  -30.0f),  180.0f, glm::vec3(1.0f)));
	tower01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y-0.05f,   30.0f),  0.0f, glm::vec3(1.0f)));
	tower01Instances.push_back(placeObject(glm::vec3( 30.0f, GROUND_Y-0.05f,   30.0f),  0.0f, glm::vec3(1.0f)));

	// wall front
	house01Instances.push_back(placeObject(glm::vec3( -8.0f, GROUND_Y, -30.0f), 90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-12.0f, GROUND_Y, -30.5f), 90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-16.0f, GROUND_Y, -30.0f), 90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-20.0f, GROUND_Y, -30.5f), 90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-24.0f, GROUND_Y, -30.0f), 90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-28.0f, GROUND_Y, -30.5f), 90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(  8.0f, GROUND_Y, -30.0f), 90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3( 12.0f, GROUND_Y, -30.5f), 90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3( 16.0f, GROUND_Y, -30.0f), 90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3( 20.0f, GROUND_Y, -30.5f), 90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3( 24.0f, GROUND_Y, -30.0f), 90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3( 28.0f, GROUND_Y, -30.5f), 90.0f, glm::vec3(1.0f)));

	// wall back
	house01Instances.push_back(placeObject(glm::vec3( -8.0f, GROUND_Y, 30.0f), -90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-12.0f, GROUND_Y, 30.5f), -90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-16.0f, GROUND_Y, 30.0f), -90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-20.0f, GROUND_Y, 30.5f), -90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-24.0f, GROUND_Y, 30.0f), -90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-28.0f, GROUND_Y, 30.5f), -90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(  8.0f, GROUND_Y, 30.0f), -90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3( 12.0f, GROUND_Y, 30.5f), -90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3( 16.0f, GROUND_Y, 30.0f), -90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3( 20.0f, GROUND_Y, 30.5f), -90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3( 24.0f, GROUND_Y, 30.0f), -90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3( 28.0f, GROUND_Y, 30.5f), -90.0f, glm::vec3(1.0f)));

	// wall left
	house01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y,   8.0f), 180.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-30.5f, GROUND_Y,  12.0f), 180.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y,  16.0f), 180.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-30.5f, GROUND_Y,  20.0f), 180.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y,  24.0f), 180.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-30.5f, GROUND_Y,  28.0f), 180.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y,  -8.0f), 180.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-30.5f, GROUND_Y, -12.0f), 180.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y, -16.0f), 180.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-30.5f, GROUND_Y, -20.0f), 180.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y, -24.0f), 180.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-30.5f, GROUND_Y, -28.0f), 180.0f, glm::vec3(1.0f)));

	// wall right
	house01Instances.push_back(placeObject(glm::vec3(30.0f, GROUND_Y,   8.0f), 0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(30.5f, GROUND_Y,  12.0f), 0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(30.0f, GROUND_Y,  16.0f), 0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(30.5f, GROUND_Y,  20.0f), 0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(30.0f, GROUND_Y,  24.0f), 0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(30.5f, GROUND_Y,  28.0f), 0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(30.0f, GROUND_Y,  -8.0f), 0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(30.5f, GROUND_Y, -12.0f), 0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(30.0f, GROUND_Y, -16.0f), 0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(30.5f, GROUND_Y, -20.0f), 0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(30.0f, GROUND_Y, -24.0f), 0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(30.5f, GROUND_Y, -28.0f), 0.0f, glm::vec3(1.0f)));

	// center square tents
	tentInstances.push_back(placeObject(glm::vec3(-5.5f, GROUND_Y,  5.5f),   45.0f, glm::vec3(1.0f)));
	tentInstances.push_back(placeObject(glm::vec3( 5.5f, GROUND_Y,  5.5f),  -45.0f, glm::vec3(1.0f)));
	tentInstances.push_back(placeObject(glm::vec3(-5.5f, GROUND_Y, -5.5f),  135.0f, glm::vec3(1.0f)));
	tentInstances.push_back(placeObject(glm::vec3( 5.5f, GROUND_Y, -5.5f), -135.0f, glm::vec3(1.0f)));

	// north path
	house01Instances.push_back(placeObject(glm::vec3(-7.0f, GROUND_Y, -14.0f),  90.0f, glm::vec3(1.0f)));
	house02Instances.push_back(placeObject(glm::vec3(-7.0f, GROUND_Y, -22.0f),  90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3( 7.0f, GROUND_Y, -14.0f), -90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3( 7.0f, GROUND_Y, -22.0f), -90.0f, glm::vec3(1.0f)));

	// south path
	house01Instances.push_back(placeObject(glm::vec3(-7.0f, GROUND_Y, 14.0f),  90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-7.0f, GROUND_Y, 22.0f),  90.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3( 7.0f, GROUND_Y, 14.0f), -90.0f, glm::vec3(1.0f)));
	house02Instances.push_back(placeObject(glm::vec3( 7.0f, GROUND_Y, 22.0f), -90.0f, glm::vec3(1.0f)));

	// west path
	house01Instances.push_back(placeObject(glm::vec3(-14.0f, GROUND_Y, -7.0f),   0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-22.0f, GROUND_Y, -7.0f),   0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(-14.0f, GROUND_Y,  7.0f), 180.0f, glm::vec3(1.0f)));
	house02Instances.push_back(placeObject(glm::vec3(-22.0f, GROUND_Y,  7.0f), 180.0f, glm::vec3(1.0f)));

	// east path
	house01Instances.push_back(placeObject(glm::vec3(14.0f, GROUND_Y, -7.0f),   0.0f, glm::vec3(1.0f)));
	house02Instances.push_back(placeObject(glm::vec3(22.0f, GROUND_Y, -7.0f),   0.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(14.0f, GROUND_Y,  7.0f), 180.0f, glm::vec3(1.0f)));
	house01Instances.push_back(placeObject(glm::vec3(22.0f, GROUND_Y,  7.0f), 180.0f, glm::vec3(1.0f)));

	// courtyard corners
	house02Instances.push_back(placeObject(glm::vec3( 20.0f, GROUND_Y,  20.0f), -135.0f, glm::vec3(1.0f)));
	house02Instances.push_back(placeObject(glm::vec3(-20.0f, GROUND_Y,  20.0f),  135.0f, glm::vec3(1.0f)));
	house02Instances.push_back(placeObject(glm::vec3(-20.0f, GROUND_Y, -20.0f),   45.0f, glm::vec3(1.0f)));
	house02Instances.push_back(placeObject(glm::vec3( 20.0f, GROUND_Y, -20.0f),  -45.0f, glm::vec3(1.0f)));

	// courtyard vaporators
	vapInstances.push_back(placeObject(glm::vec3( 13.0f, GROUND_Y,  13.0f),  0.0f, glm::vec3(1.0f)));
	vapInstances.push_back(placeObject(glm::vec3(-13.0f, GROUND_Y,  13.0f), 30.0f, glm::vec3(1.0f)));
	vapInstances.push_back(placeObject(glm::vec3(-13.0f, GROUND_Y, -13.0f), 60.0f, glm::vec3(1.0f)));
	vapInstances.push_back(placeObject(glm::vec3( 13.0f, GROUND_Y, -13.0f), 90.0f, glm::vec3(1.0f)));
	// arch vaporators
	vapInstances.push_back(placeObject(glm::vec3(  4.5f, GROUND_Y,  26.5f), 0.0f, glm::vec3(1.0f)));
	vapInstances.push_back(placeObject(glm::vec3( -4.5f, GROUND_Y, -26.5f), 0.0f, glm::vec3(1.0f)));
	vapInstances.push_back(placeObject(glm::vec3( 26.5f, GROUND_Y,  -4.5f), 0.0f, glm::vec3(1.0f)));
	vapInstances.push_back(placeObject(glm::vec3(-26.5f, GROUND_Y,   4.5f), 0.0f, glm::vec3(1.0f)));

	// courtyard crates
	crate01Instances.push_back(placeObject(glm::vec3( 11.0f, GROUND_Y,  15.5f),  15.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 11.8f, GROUND_Y,  16.8f),  40.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-15.5f, GROUND_Y,  11.0f), -20.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-16.8f, GROUND_Y,  11.8f),  10.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-11.0f, GROUND_Y, -15.5f),  30.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-11.8f, GROUND_Y, -16.8f), -15.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 15.5f, GROUND_Y, -11.0f),  25.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3( 16.8f, GROUND_Y, -11.8f),  -5.0f, glm::vec3(1.0f)));
	// center square crates
	crate01Instances.push_back(placeObject(glm::vec3(-5.5f - CRATE_W * 0.5f, GROUND_Y, 5.5f), 10.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-5.5f + CRATE_W * 0.5f, GROUND_Y, 5.5f), -15.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-5.5f, GROUND_Y + CRATE_H, 5.5f), 35.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 5.5f, GROUND_Y, 5.5f - CRATE_W * 0.5f), 5.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 5.5f, GROUND_Y, 5.5f + CRATE_W * 0.5f), -20.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3( 5.5f, GROUND_Y + CRATE_H, 5.5f), 15.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-5.5f, GROUND_Y, -5.5f - CRATE_W * 0.5f), 25.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-5.5f, GROUND_Y, -5.5f + CRATE_W * 0.5f), 0.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-5.5f, GROUND_Y + CRATE_H, -5.5f), -30.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3( 5.5f - CRATE_W * 0.5f, GROUND_Y, -5.5f), -10.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3( 5.5f + CRATE_W * 0.5f, GROUND_Y, -5.5f), 20.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 5.5f, GROUND_Y + CRATE_H, -5.5f), 45.0f, glm::vec3(1.0f)));
	// arch crates
	crate01Instances.push_back(placeObject(glm::vec3( -4.2f, GROUND_Y,  25.5f), 0.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( -4.2f, GROUND_Y + CRATE_H,  25.5f), 20.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(  4.2f, GROUND_Y, -25.5f), 10.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(  4.2f, GROUND_Y + CRATE_H, -25.5f), -15.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3( 25.5f, GROUND_Y,  4.2f), -5.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3( 25.5f, GROUND_Y + CRATE_H,  4.2f), 30.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-25.5f, GROUND_Y, -4.2f), 15.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-25.5f, GROUND_Y + CRATE_H, -4.2f), -10.0f, glm::vec3(1.0f)));
	// outer corner crates
	crate01Instances.push_back(placeObject(glm::vec3(24.5f - CRATE_W, GROUND_Y, 24.5f), 0.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(24.5f, GROUND_Y, 24.5f), 5.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(24.5f + CRATE_W, GROUND_Y, 24.5f), -5.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(24.5f - CRATE_W, GROUND_Y + CRATE_H, 24.5f), 10.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(24.5f + CRATE_W, GROUND_Y + CRATE_H, 24.5f), -8.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(24.5f, GROUND_Y + CRATE_H, 24.5f), 25.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-24.5f, GROUND_Y, -24.5f - CRATE_W), 0.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-24.5f, GROUND_Y, -24.5f), 8.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-24.5f, GROUND_Y, -24.5f + CRATE_W), -6.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-24.5f, GROUND_Y + CRATE_H, -24.5f - CRATE_W), 12.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-24.5f, GROUND_Y + CRATE_H, -24.5f + CRATE_W), -4.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-24.5f, GROUND_Y + CRATE_H, -24.5f), -20.0f, glm::vec3(1.0f)));
	// path entrance crates
	crate02Instances.push_back(placeObject(glm::vec3(  4.0f, GROUND_Y,  10.5f), 10.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(  4.0f, GROUND_Y + CRATE_H,  10.5f), -12.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3( -4.0f, GROUND_Y, -10.5f), -5.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( -4.0f, GROUND_Y + CRATE_H, -10.5f), 20.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 10.5f, GROUND_Y,  -4.0f), 15.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 10.5f, GROUND_Y + CRATE_H,  -4.0f), -10.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-10.5f, GROUND_Y,   4.0f), 0.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-10.5f, GROUND_Y + CRATE_H,   4.0f), 25.0f, glm::vec3(1.0f)));
	// courtyard side crates
	crate01Instances.push_back(placeObject(glm::vec3( 15.5f, GROUND_Y, 11.0f), 0.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 15.5f + CRATE_W, GROUND_Y, 11.0f), 8.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3( 15.5f, GROUND_Y, 11.0f + CRATE_W), -6.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 15.5f, GROUND_Y + CRATE_H, 11.0f), 30.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-11.0f, GROUND_Y, 15.5f), 5.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-11.0f - CRATE_W, GROUND_Y, 15.5f), -10.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-11.0f, GROUND_Y, 15.5f + CRATE_W), 12.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-11.0f, GROUND_Y + CRATE_H, 15.5f), -25.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-15.5f, GROUND_Y, -11.0f), -8.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-15.5f - CRATE_W, GROUND_Y, -11.0f), 4.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-15.5f, GROUND_Y, -11.0f - CRATE_W), 15.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-15.5f, GROUND_Y + CRATE_H, -11.0f), -35.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 11.0f, GROUND_Y, -15.5f), -4.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 11.0f + CRATE_W, GROUND_Y, -15.5f), 10.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3( 11.0f, GROUND_Y, -15.5f - CRATE_W), -9.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3( 11.0f, GROUND_Y + CRATE_H, -15.5f), 20.0f, glm::vec3(1.0f)));
	// outer path crates
	crate01Instances.push_back(placeObject(glm::vec3( 25.5f, GROUND_Y, 13.0f - CRATE_W), 0.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 25.5f, GROUND_Y, 13.0f), 4.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3( 25.5f, GROUND_Y, 13.0f + CRATE_W), -3.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 25.5f, GROUND_Y + CRATE_H, 13.0f - CRATE_W * 0.5f), 18.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-13.0f - CRATE_W, GROUND_Y, 25.5f), -2.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-13.0f, GROUND_Y, 25.5f), 6.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-13.0f + CRATE_W, GROUND_Y, 25.5f), 0.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-13.0f + CRATE_W * 0.5f, GROUND_Y + CRATE_H, 25.5f), -22.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-25.5f, GROUND_Y, -13.0f - CRATE_W), 3.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3(-25.5f, GROUND_Y, -13.0f), -5.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-25.5f, GROUND_Y, -13.0f + CRATE_W), 7.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3(-25.5f, GROUND_Y + CRATE_H, -13.0f + CRATE_W * 0.5f), 28.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 13.0f - CRATE_W, GROUND_Y, -25.5f), 5.0f, glm::vec3(1.0f)));
	crate02Instances.push_back(placeObject(glm::vec3( 13.0f, GROUND_Y, -25.5f), -4.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3( 13.0f + CRATE_W, GROUND_Y, -25.5f), 2.0f, glm::vec3(1.0f)));
	crate01Instances.push_back(placeObject(glm::vec3( 13.0f - CRATE_W * 0.5f, GROUND_Y + CRATE_H, -25.5f), -15.0f, glm::vec3(1.0f)));

	// path props and courtyard corner props
	prop01Instances.push_back(placeObject(glm::vec3(  3.8f, GROUND_Y,  18.0f),  20.0f, glm::vec3(1.0f)));
	prop02Instances.push_back(placeObject(glm::vec3( 18.0f, GROUND_Y,   3.8f),  90.0f, glm::vec3(1.0f)));
	prop03Instances.push_back(placeObject(glm::vec3( -3.8f, GROUND_Y,  18.0f),  45.0f, glm::vec3(1.0f)));
	prop04Instances.push_back(placeObject(glm::vec3(-18.0f, GROUND_Y,   3.8f), -60.0f, glm::vec3(1.0f)));
	prop05Instances.push_back(placeObject(glm::vec3( -3.8f, GROUND_Y, -18.0f),   0.0f, glm::vec3(1.0f)));
	prop01Instances.push_back(placeObject(glm::vec3(-18.0f, GROUND_Y,  -3.8f), -30.0f, glm::vec3(1.0f)));
	prop02Instances.push_back(placeObject(glm::vec3(  3.8f, GROUND_Y, -18.0f),   0.0f, glm::vec3(1.0f)));
	prop04Instances.push_back(placeObject(glm::vec3( 18.0f, GROUND_Y,  -3.8f),  15.0f, glm::vec3(1.0f)));
	prop03Instances.push_back(placeObject(glm::vec3( 25.0f, GROUND_Y, -25.0f),   0.0f, glm::vec3(1.0f)));
	prop05Instances.push_back(placeObject(glm::vec3(-25.0f, GROUND_Y,  25.0f),  30.0f, glm::vec3(1.0f)));

	addColliders(house01Instances, 2.2f);
	addColliders(house02Instances, 2.5f);
	addColliders(tower01Instances, 6.0f);
	addColliders(tower02Instances, 4.0f);
	addColliders(vapInstances,     0.5f);
	addColliders(crate01Instances, 0.6f);
	addColliders(crate02Instances, 0.6f);
}