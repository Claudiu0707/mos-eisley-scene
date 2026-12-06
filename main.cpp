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

// matrices
glm::mat4 model;
glm::mat4 view;
glm::mat4 projection;
glm::mat3 normalMatrix;

// light parameters
glm::vec3 lightDir;
glm::vec3 lightColor;
const int NR_POINT_LIGHTS = 4;
glm::vec3 pointLights[NR_POINT_LIGHTS] = {
	glm::vec3( 22.5f, 0.7f,   4.5f),
	glm::vec3(-13.5f, 0.7f,   4.5f),
	glm::vec3(  4.5f, 0.7f,  13.5f),
	glm::vec3( -4.5f, 0.7f,  14.5f),
};
glm::vec3 pointLightColor(3.0f, 1.8f, 0.6f);


// shader uniform locations
GLint viewLoc;
GLint projectionLoc;
GLint normalMatrixLoc;
GLint lightDirLoc;
GLint lightColorLoc;

int retina_width, retina_height;

// camera
gps::Camera myCamera(
    glm::vec3(0.0f, 0.0f, 0.0f),
    glm::vec3(0.0f, 0.0f, -10.0f),
    glm::vec3(0.0f, 1.0f, 0.0f));

GLfloat cameraSpeed = 0.1f;
float pitch = 0, yaw = 0;
double lastX = 512.0, lastY = 384.0;
bool firstMouse = true, moved = false, fly = false;

GLboolean pressedKeys[1024];

// shadows
GLuint shadowMapFBO;
GLuint depthMapTexture;
gps::Shader depthMapShader;
const unsigned int SHADOW_WIDTH = 16384;
const unsigned int SHADOW_HEIGHT = 16384;

// shaders
gps::Shader myBasicShader;

// skybox
gps::SkyBox skybox;
gps::Shader skyboxShader;

// ground
gps::Model3D ground;
glm::mat4 groundModel;
GLint texTilingLoc;

// rendering settings
GLenum renderMode = GL_FILL;

float atstSwing = 0.0f;              // current hip angle (degrees)
const float ATST_HIP_Y = 4.25f;      // hip pivot, from the model
const float ATST_HIP_Z = -1.92f;
const float ATST_SWING = 15.0f;      // max leg swing

gps::Model3D arch, crate01, crate02, house01, house02, prop01, prop02, prop03, prop04, prop05, tent, tower01, tower02, vap, sandcrawler,
stardestroyer, tiefighter, falcon, r2d2, atstHead, atstLegsL, atstLegsR, atstFeetL, atstFeetR;

std::vector<glm::mat4>  archInstances, crate01Instances, crate02Instances, house01Instances, house02Instances, prop01Instances,
						prop02Instances, prop03Instances, prop04Instances, prop05Instances, tentInstances, tower01Instances,
						tower02Instances, vapInstances, sandcrawlerInstances, sdInstances, tfInstances, mfInstances, r2d2Instance, atstInstances;
void instantiateObjects();

int flatShading = 0;
GLint flatShadingLoc;

// Animation
#define ANIM_MOVE   0   // values = how much to move on x, y, z (in the object's local space)
#define ANIM_ROTATE 1   // values = how many degrees to rotate around x, y, z (around the object's center)
#define ANIM_WAIT   2   // do nothing, just wait
#define ANIM_TURN   3
// keeps the state of one animated object
struct Animation {
	glm::mat4* matrix;       // pointer to the model matrix of the instance we animate
	glm::mat4 startMatrix;   // the initial matrix, used to restart the loop
	int step = 0;            // which animate() call from the sequence is running now
	float timer = 0.0f;      // how long the current step has been running
};

Animation r2d2Anim;
Animation formationAnim;      // animates the invisible "leader" of the formation
Animation atstAnim;
const float ATST_FWD = 1.0f;   // set to -1.0f if he walks backwards
glm::mat4 formationMatrix;    // the leader's matrix
glm::mat4 tieOffset[3];       // where each TIE sits relative to the leader
const float FWD = -1.0f;      // direction the TIEs fly in; set it to 1.0f if they fly backwards

float deltaTime = 0.0f;      // time between frames, so the speed doesn't depend on the FPS
float lastFrameTime = 0.0f;

GLenum glCheckError_(const char *file, int line)
{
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

	// use the framebuffer size (in pixels), which can differ from the window size on high-DPI screens
	glfwGetFramebufferSize(window, &retina_width, &retina_height);
	if (retina_width == 0 || retina_height == 0) return;   // window minimized

	glViewport(0, 0, retina_width, retina_height);

	// rebuild the projection with the new aspect ratio and send it to the shader
	projection = glm::perspective(glm::radians(45.0f),
								  (float)retina_width / (float)retina_height,
								  0.1f, 400.0f);
	myBasicShader.useShaderProgram();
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
		if (action == GLFW_PRESS)   cameraSpeed = 0.2f;
		if (action == GLFW_RELEASE) cameraSpeed = 0.1f;
	}

	if (action == GLFW_PRESS) {
		if (key == GLFW_KEY_1) renderMode = GL_FILL;
		if (key == GLFW_KEY_2) renderMode = GL_LINE;
		if (key == GLFW_KEY_3) renderMode = GL_POINT;
		if (key == GLFW_KEY_F) fly = !fly;
		if (key == GLFW_KEY_4) flatShading = 0;
		if (key == GLFW_KEY_5) flatShading = 1;
	}
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
	if (firstMouse) {
		lastX = xpos;
		lastY = ypos;
		firstMouse = false;
	}
	double xdelta = lastX - xpos;
	double ydelta = lastY - ypos;
	lastX = xpos;
	lastY = ypos;

	const float sensitivity = 0.003f;
	yaw += xdelta * sensitivity;
	pitch += ydelta * sensitivity;

	// prevent gimbal lock
	if (pitch > 1.57f) pitch = 1.57f;
	else if (pitch < -1.57f) pitch = -1.57f;;
}

void processMovement() {
	if (pressedKeys[GLFW_KEY_W]) {
		myCamera.move(gps::MOVE_FORWARD, cameraSpeed, fly);
		moved = true;
	}

	if (pressedKeys[GLFW_KEY_S]) {
		myCamera.move(gps::MOVE_BACKWARD, cameraSpeed, fly);
		moved = true;
	}

	if (pressedKeys[GLFW_KEY_A]) {
		myCamera.move(gps::MOVE_LEFT, cameraSpeed, fly);
		moved = true;
	}

	if (pressedKeys[GLFW_KEY_D]) {
		myCamera.move(gps::MOVE_RIGHT, cameraSpeed, fly);
		moved = true;
	}

	if (pitch != 0.0f || yaw != 0.0f) {
		myCamera.rotate(pitch, yaw);
		pitch = 0.0f;
		yaw = 0.0f;
		moved = true;
	}

	// ---- Millennium Falcon controls ----
	const float falconSpeed = 15.0f;     // units per second
	const float falconRotSpeed = 60.0f;  // degrees per second
	glm::mat4& falcon = mfInstances[0];

	// arrow keys: move in world space (X/Z plane)
	glm::vec3 falconMove(0.0f);
	if (pressedKeys[GLFW_KEY_UP])    falconMove.z -= 1.0f;
	if (pressedKeys[GLFW_KEY_DOWN])  falconMove.z += 1.0f;
	if (pressedKeys[GLFW_KEY_LEFT])  falconMove.x -= 1.0f;
	if (pressedKeys[GLFW_KEY_RIGHT]) falconMove.x += 1.0f;
	if (falconMove != glm::vec3(0.0f)) {
		falcon = glm::translate(glm::mat4(1.0f), falconMove * falconSpeed * deltaTime) * falcon;
	}

	// Q / E: rotate around its own vertical axis
	if (pressedKeys[GLFW_KEY_Q]) {
		falcon = glm::rotate(falcon, glm::radians( falconRotSpeed * deltaTime), glm::vec3(0.0f, 1.0f, 0.0f));
	}
	if (pressedKeys[GLFW_KEY_E]) {
		falcon = glm::rotate(falcon, glm::radians(-falconRotSpeed * deltaTime), glm::vec3(0.0f, 1.0f, 0.0f));
	}

	if (moved) {
		view = myCamera.getViewMatrix();
		myBasicShader.useShaderProgram();
		glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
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
	myBasicShader.loadShader(
        "shaders/basic.vert",
        "shaders/basic.frag");

	skyboxShader.loadShader(
		"shaders/skyboxShader.vert",
		"shaders/skyboxShader.frag");

	depthMapShader.loadShader("shaders/depthMap.vert",
		"shaders/depthMap.frag");
	skyboxShader.useShaderProgram();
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

glm::mat4 placeObject(glm::vec3 pos, float rotationDeg = 0.0f, float scale = 1.0f) {
	glm::mat4 m = glm::translate(glm::mat4(1.0f), pos);
	m = glm::rotate(m, glm::radians(rotationDeg), glm::vec3(0.0f, 1.0f, 0.0f));
	m = glm::scale(m, glm::vec3(scale));
	return m;
}

void initUniforms() {
	myBasicShader.useShaderProgram();


	// get view matrix for current camera
	view = myCamera.getViewMatrix();
	viewLoc = glGetUniformLocation(myBasicShader.shaderProgram, "view");
	// send view matrix to shader
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    // compute normal matrix
	normalMatrixLoc = glGetUniformLocation(myBasicShader.shaderProgram, "normalMatrix");

	// create projection matrix
	projection = glm::perspective(glm::radians(45.0f),
                               (float)retina_width / (float) retina_height,
                               0.1f, 400.0f);
	projectionLoc = glGetUniformLocation(myBasicShader.shaderProgram, "projection");
	// send projection matrix to shader
	glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));	

	// set point light
	glUniform3fv(glGetUniformLocation(myBasicShader.shaderProgram, "pointLightPos"),
				 NR_POINT_LIGHTS, glm::value_ptr(pointLights[0]));
	glUniform3fv(glGetUniformLocation(myBasicShader.shaderProgram, "pointLightColor"), 1, glm::value_ptr(pointLightColor));

	//set the light direction (direction towards the light)
	lightDir = glm::vec3(0.0f, 1.0f, 1.0f);
	lightDirLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightDir");
	// send light dir to shader
	glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));

	// set light color
	lightColor = glm::vec3(1.0f, 0.91f, 0.722f); //orange-ish light
	lightColorLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightColor");
	// send light color to shader
	glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));

	texTilingLoc = glGetUniformLocation(myBasicShader.shaderProgram, "texTiling");

	// set ground position
	groundModel = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -1.5f, 0.0f));
	groundModel = glm::scale(groundModel, glm::vec3(10.0f, 1.0f, 10.0f));

	flatShadingLoc = glGetUniformLocation(myBasicShader.shaderProgram, "flatShading");

	// instantiate objects (place later in another file)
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
	glm::mat4 lightView = glm::lookAt(lightDir * 100.0f, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
	const GLfloat near_plane = 5.0f, far_plane = 200.0f;
	glm::mat4 lightProjection = glm::ortho(-65.0f, 85.0f, -45.0f, 55.0f, near_plane, far_plane);
	glm::mat4 lightSpaceTrMatrix = lightProjection * lightView;
	return lightSpaceTrMatrix;
}

// ---------------- ANIMATION FUNCTIONS ----------------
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

// does one frame of an instruction. The full "values" amount is spread over "duration" seconds.
// When the time runs out it goes to the next step of the sequence.
void animate(Animation& anim, int instruction, glm::vec3 values, float duration) {
	float dt = deltaTime;
	if (anim.timer + dt > duration) {
		dt = duration - anim.timer;   // don't go past the end of the step
	}
	float fraction = dt / duration;    // how much of the step we do in this frame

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

// R2-D2 patrols a small square in the market, looks around, then does a happy spin
void animateR2D2() {
	switch (r2d2Anim.step) {
		// walk a 3x3 square
		case 0:  animate(r2d2Anim, ANIM_MOVE,   glm::vec3(0.0f, 0.0f, 3.0f),  2.0f); break;
		case 1:  animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, 90.0f, 0.0f), 1.0f); break;
		case 2:  animate(r2d2Anim, ANIM_MOVE,   glm::vec3(0.0f, 0.0f, 3.0f),  2.0f); break;
		case 3:  animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, 90.0f, 0.0f), 1.0f); break;
		case 4:  animate(r2d2Anim, ANIM_MOVE,   glm::vec3(0.0f, 0.0f, 3.0f),  2.0f); break;
		case 5:  animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, 90.0f, 0.0f), 1.0f); break;
		case 6:  animate(r2d2Anim, ANIM_MOVE,   glm::vec3(0.0f, 0.0f, 3.0f),  2.0f); break;
		case 7:  animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, 90.0f, 0.0f), 1.0f); break;
			// look left, look right, back to the front
		case 8:  animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, 30.0f, 0.0f),  0.5f); break;
		case 9:  animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, -60.0f, 0.0f), 1.0f); break;
		case 10: animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, 30.0f, 0.0f),  0.5f); break;
			// happy spin
		case 11: animate(r2d2Anim, ANIM_ROTATE, glm::vec3(0.0f, 360.0f, 0.0f), 1.5f); break;
		case 12: animate(r2d2Anim, ANIM_WAIT,   glm::vec3(0.0f),               1.0f); break;
		default: restartAnimation(r2d2Anim); break;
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

void animateATST() {
	const int STEPS = 6;          // must be even
	const float STRIDE = 2.2f;    // matches a 15° swing, so the feet don't slide
	const float STEP_TIME = 0.8f;

	int s = atstAnim.step;
	int walkStep = -1;
	if (s < STEPS) walkStep = s;
	else if (s > STEPS && s < 2 * STEPS + 1) walkStep = s - STEPS - 1;

	if (walkStep >= 0) {
		// one leg forward on even steps, the other on odd steps
		float t = walkStep * STEP_TIME + atstAnim.timer;
		atstSwing = ATST_SWING * sin(3.14159265f * t / STEP_TIME);
		animate(atstAnim, ANIM_MOVE, glm::vec3(0.0f, 0.0f, ATST_FWD * STRIDE), STEP_TIME);
	}
	else if (s == STEPS || s == 2 * STEPS + 1) {
		atstSwing = 0.0f;   // legs together while turning
		animate(atstAnim, ANIM_ROTATE, glm::vec3(0.0f, 180.0f, 0.0f), 2.0f);
	}
	else {
		restartAnimation(atstAnim);
	}
}

// the formation flies a racetrack path over the city
void animateFormation() {
	switch (formationAnim.step) {
		case 0: animate(formationAnim, ANIM_MOVE, glm::vec3(0.0f, -6.0f, FWD * 800.0f),   5.0f); break; // dive over the center
		case 1: animate(formationAnim, ANIM_TURN, glm::vec3(0.0f, 180.0f, FWD * 110.0f), 0.5f); break; // wide U-turn
		case 2: animate(formationAnim, ANIM_MOVE, glm::vec3(0.0f, 6.0f, FWD * 1600.0f),   10.0f); break; // long pass, climb back
		case 3: animate(formationAnim, ANIM_TURN, glm::vec3(0.0f, 180.0f, FWD * 110.0f), 0.5f); break; // wide U-turn
		case 4: animate(formationAnim, ANIM_MOVE, glm::vec3(0.0f, 0.0f, FWD * 800.0f),    5.0f); break; // back to start
		default: restartAnimation(formationAnim); break;
	}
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

void updateAnimations() {
	animateR2D2();
	animateFormation();
	for (int i = 0; i < 3; i++) {
		tfInstances[i] = formationMatrix * tieOffset[i];   // each TIE follows the leader
	}
	animateATST();
}

void renderObject(gps::Shader& shader, gps::Model3D& object, const glm::mat4& modelMatrix, float texTiling = 1.0f, bool depthPass = false) {
	shader.useShaderProgram();

	glUniformMatrix4fv(glGetUniformLocation(shader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelMatrix));

	if (!depthPass) {
		glUniform1f(texTilingLoc, texTiling);
		glm::mat3 normalMatrix = glm::mat3(glm::inverseTranspose(view * modelMatrix));
		glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));
	}

	object.Draw(shader);
}

void renderScene() {
	// depth map rendering
	depthMapShader.useShaderProgram();
	glUniformMatrix4fv(glGetUniformLocation(depthMapShader.shaderProgram, "lightSpaceTrMatrix"),
										1, GL_FALSE, glm::value_ptr(computeLightSpaceTrMatrix()));
	glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
	glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
	glClear(GL_DEPTH_BUFFER_BIT);
	renderObject(depthMapShader, ground, groundModel, 50.0f, true);
	for (const glm::mat4& houseMatrix : house01Instances) renderObject(depthMapShader, house01, houseMatrix, 1.0f, true);
	for (const glm::mat4& houseMatrix : house02Instances) renderObject(depthMapShader, house02, houseMatrix, 1.0f, true);
	for (const glm::mat4& m : archInstances)    renderObject(depthMapShader, arch,    m, 1.0f, true);
	for (const glm::mat4& m : tower01Instances) renderObject(depthMapShader, tower01, m, 1.0f, true);
	for (const glm::mat4& m : tower02Instances) renderObject(depthMapShader, tower02, m, 1.0f, true);
	for (const glm::mat4& m : tentInstances)    renderObject(depthMapShader, tent,    m, 1.0f, true);
	for (const glm::mat4& m : vapInstances)     renderObject(depthMapShader, vap,     m, 1.0f, true);
	for (const glm::mat4& m : crate01Instances) renderObject(depthMapShader, crate01, m, 1.0f, true);
	for (const glm::mat4& m : crate02Instances) renderObject(depthMapShader, crate02, m, 1.0f, true);
	for (const glm::mat4& m : prop01Instances)  renderObject(depthMapShader, prop01,  m, 1.0f, true);
	for (const glm::mat4& m : prop02Instances)  renderObject(depthMapShader, prop02,  m, 1.0f, true);
	for (const glm::mat4& m : prop03Instances)  renderObject(depthMapShader, prop03,  m, 1.0f, true);
	for (const glm::mat4& m : prop04Instances)  renderObject(depthMapShader, prop04,  m, 1.0f, true);
	for (const glm::mat4& m : prop05Instances)  renderObject(depthMapShader, prop05,  m, 1.0f, true);
	for (const glm::mat4& m : sandcrawlerInstances)  renderObject(depthMapShader, sandcrawler,  m, 1.0f, true);
	for (const glm::mat4& m : sdInstances)  renderObject(depthMapShader, stardestroyer,  m, 1.0f, true);
	for (const glm::mat4& m : tfInstances)  renderObject(depthMapShader, tiefighter,  m, 1.0f, true);
	for (const glm::mat4& m : mfInstances)  renderObject(depthMapShader, falcon,  m, 1.0f, true);
	for (const glm::mat4& m : r2d2Instance)  renderObject(depthMapShader, r2d2,  m, 1.0f, true);

	glm::mat4 atstBody, atstL, atstR;
	atstMatrices(atstBody, atstL, atstR);
	renderObject(depthMapShader, atstHead,  atstBody, 1.0f, true);
	renderObject(depthMapShader, atstLegsL, atstL,    1.0f, true);
	renderObject(depthMapShader, atstFeetL, atstL,    1.0f, true);
	renderObject(depthMapShader, atstLegsR, atstR,    1.0f, true);
	renderObject(depthMapShader, atstFeetR, atstR,    1.0f, true);
	glBindFramebuffer(GL_FRAMEBUFFER, 0);


	// main framebuffer rendering
	glPolygonMode(GL_FRONT_AND_BACK, renderMode);
	glViewport(0, 0, retina_width, retina_height);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	myBasicShader.useShaderProgram();
	view = myCamera.getViewMatrix();
	glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
	glUniform1i(flatShadingLoc, flatShading);
	// lightRotation = glm::rotate(glm::mat4(1.0f), glm::radians(lightAngle), glm::vec3(0.0f, 1.0f, 0.0f));
	glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));
	glActiveTexture(GL_TEXTURE3);
	glBindTexture(GL_TEXTURE_2D, depthMapTexture);
	glUniform1i(glGetUniformLocation(myBasicShader.shaderProgram, "shadowMap"), 3);
	glUniformMatrix4fv(glGetUniformLocation(myBasicShader.shaderProgram, "lightSpaceTrMatrix"),
										1, GL_FALSE, glm::value_ptr(computeLightSpaceTrMatrix()));


	renderObject(myBasicShader, ground, groundModel, 50.0f);
	for (const glm::mat4& houseMatrix : house01Instances) renderObject(myBasicShader, house01, houseMatrix, 1.0f);
	for (const glm::mat4& houseMatrix : house02Instances) renderObject(myBasicShader, house02, houseMatrix, 1.0f);
	for (const glm::mat4& m : archInstances)    renderObject(myBasicShader, arch,    m, 1.0f);
	for (const glm::mat4& m : tower01Instances) renderObject(myBasicShader, tower01, m, 1.0f);
	for (const glm::mat4& m : tower02Instances) renderObject(myBasicShader, tower02, m, 1.0f);
	for (const glm::mat4& m : tentInstances)    renderObject(myBasicShader, tent,    m, 1.0f);
	for (const glm::mat4& m : vapInstances)     renderObject(myBasicShader, vap,     m, 1.0f);
	for (const glm::mat4& m : crate01Instances) renderObject(myBasicShader, crate01, m, 1.0f);
	for (const glm::mat4& m : crate02Instances) renderObject(myBasicShader, crate02, m, 1.0f);
	for (const glm::mat4& m : prop01Instances)  renderObject(myBasicShader, prop01,  m, 1.0f);
	for (const glm::mat4& m : prop02Instances)  renderObject(myBasicShader, prop02,  m, 1.0f);
	for (const glm::mat4& m : prop03Instances)  renderObject(myBasicShader, prop03,  m, 1.0f);
	for (const glm::mat4& m : prop04Instances)  renderObject(myBasicShader, prop04,  m, 1.0f);
	for (const glm::mat4& m : prop05Instances)  renderObject(myBasicShader, prop05,  m, 1.0f);
	for (const glm::mat4& m : sandcrawlerInstances)  renderObject(myBasicShader, sandcrawler,  m, 1.0f);
	for (const glm::mat4& m : sdInstances)  renderObject(myBasicShader, stardestroyer,  m, 1.0f);
	for (const glm::mat4& m : tfInstances)  renderObject(myBasicShader, tiefighter,  m, 1.0f);
	for (const glm::mat4& m : mfInstances)  renderObject(myBasicShader, falcon,  m, 1.0f);
	for (const glm::mat4& m : r2d2Instance)  renderObject(myBasicShader, r2d2,  m, 1.0f);
	renderObject(myBasicShader, atstHead,  atstBody, 1.0f);
	renderObject(myBasicShader, atstLegsL, atstL,    1.0f);
	renderObject(myBasicShader, atstFeetL, atstL,    1.0f);
	renderObject(myBasicShader, atstLegsR, atstR,    1.0f);
	renderObject(myBasicShader, atstFeetR, atstR,    1.0f);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	skybox.Draw(skyboxShader, view, projection);
}

void cleanup() {
    myWindow.Delete();
    //cleanup code for your own data
	house01Instances.clear();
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
	    renderScene();

		glfwPollEvents();
		glfwSwapBuffers(myWindow.getWindow());

		glCheckError();
	}

	cleanup();

    return EXIT_SUCCESS;
}

void instantiateObjects() {
	const float GROUND_Y = -1.5f;
	const float CRATE_W = 0.65f;
	const float CRATE_H = 0.55f;

	// special objects
	sandcrawlerInstances.push_back(placeObject(glm::vec3(65.0, GROUND_Y, 0),125.0f,1.0f));
	// atst
	atstInstances.push_back(placeObject(glm::vec3(-8.0f, GROUND_Y, 50.0f), 90.0f, 1.0f));
	// star destroyers
	sdInstances.push_back(placeObject(glm::vec3(-20.0f, 72.0f, 58.0f), -45.0f, 0.04f));
	sdInstances.push_back(placeObject(glm::vec3( 12.0f, 56.0f, 70.0f), -65.0f, 0.04f));
	// flying tf
	tfInstances.push_back(placeObject(glm::vec3(-15.0, 32, 7),0.0f, 1.0f));
	tfInstances.push_back(placeObject(glm::vec3(0.0, 37, 5),0.0f, 1.0f));
	tfInstances.push_back(placeObject(glm::vec3(15.0, 32, 5),0.0f, 1.0f));


	tfInstances.push_back(placeObject(glm::vec3(-60.0, GROUND_Y, 0),-90.0f, 1.0f));
	tfInstances.push_back(placeObject(glm::vec3(-50.0, GROUND_Y, 13),68.0f, 1.0f));
	tfInstances.push_back(placeObject(glm::vec3(-57.0, GROUND_Y, -10),-39.0f, 1.0f));
	mfInstances.push_back(placeObject(glm::vec3(-20.0f, 2.0f, -60.0f),73.0f, 0.5f));
	r2d2Instance.push_back(placeObject(glm::vec3(0.0f,  GROUND_Y, 0.0f),0.0f, 1.0f));

	// arches
	archInstances.push_back(placeObject(glm::vec3(  0.0f, GROUND_Y,-30.0f),   0.0f, 1.0f));
	archInstances.push_back(placeObject(glm::vec3(  0.0f, GROUND_Y, 30.0f),   0.0f, 1.0f));
	archInstances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y,  0.0f), -90.0f, 1.0f));
	archInstances.push_back(placeObject(glm::vec3( 30.0f, GROUND_Y,  0.0f),  90.0f, 1.0f));

	// towers
	tower01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y,  -30.0f),  180.0f, 1.0f));
	tower01Instances.push_back(placeObject(glm::vec3( 30.0f, GROUND_Y,  -30.0f),  180.0f, 1.0f));
	tower01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y,   30.0f),  0.0f, 1.0f));
	tower01Instances.push_back(placeObject(glm::vec3( 30.0f, GROUND_Y,   30.0f),  0.0f, 1.0f));

	// wall front
	house01Instances.push_back(placeObject(glm::vec3(-8.0f, GROUND_Y, -30.0f),  90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-12.0f, GROUND_Y, -30.5f), 90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-16.0f, GROUND_Y, -30.0f), 90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-20.0f, GROUND_Y, -30.5f), 90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-24.0f, GROUND_Y, -30.0f), 90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-28.0f, GROUND_Y, -30.5f), 90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(  8.0f, GROUND_Y, -30.0f), 90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 12.0f, GROUND_Y, -30.5f), 90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 16.0f, GROUND_Y, -30.0f), 90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 20.0f, GROUND_Y, -30.5f), 90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 24.0f, GROUND_Y, -30.0f), 90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 28.0f, GROUND_Y, -30.5f), 90.0f, 1.0f));

	// wall back
	house01Instances.push_back(placeObject(glm::vec3(-8.0f, GROUND_Y, 30.0f), -90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-12.0f, GROUND_Y,30.5f), -90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-16.0f, GROUND_Y,30.0f), -90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-20.0f, GROUND_Y,30.5f), -90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-24.0f, GROUND_Y,30.0f), -90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-28.0f, GROUND_Y,30.5f), -90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(  8.0f, GROUND_Y,30.0f), -90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 12.0f, GROUND_Y,30.5f), -90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 16.0f, GROUND_Y,30.0f), -90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 20.0f, GROUND_Y,30.5f), -90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 24.0f, GROUND_Y,30.0f), -90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 28.0f, GROUND_Y,30.5f), -90.0f, 1.0f));

	// wall left
	house01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y, 8.0f),  180.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-30.5f, GROUND_Y,12.0f),  180.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y,16.0f),  180.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-30.5f, GROUND_Y,20.0f),  180.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y,24.0f),  180.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-30.5f, GROUND_Y,28.0f),  180.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y, -8.0f), 180.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-30.5f, GROUND_Y,-12.0f), 180.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y,-16.0f), 180.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-30.5f, GROUND_Y,-20.0f), 180.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-30.0f, GROUND_Y,-24.0f), 180.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-30.5f, GROUND_Y,-28.0f), 180.0f, 1.0f));

	// wall right
	house01Instances.push_back(placeObject(glm::vec3(30.0f, GROUND_Y, 8.0f),  0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(30.5f, GROUND_Y,12.0f),  0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(30.0f, GROUND_Y,16.0f),  0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(30.5f, GROUND_Y,20.0f),  0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(30.0f, GROUND_Y,24.0f),  0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(30.5f, GROUND_Y,28.0f),  0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(30.0f, GROUND_Y, -8.0f), 0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(30.5f, GROUND_Y,-12.0f), 0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(30.0f, GROUND_Y,-16.0f), 0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(30.5f, GROUND_Y,-20.0f), 0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(30.0f, GROUND_Y,-24.0f), 0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(30.5f, GROUND_Y,-28.0f), 0.0f, 1.0f));


	// ---------- CENTER SQUARE: market tents around R2-D2 ----------
	tentInstances.push_back(placeObject(glm::vec3(-5.5f, GROUND_Y,  5.5f),   45.0f, 1.0f));
	tentInstances.push_back(placeObject(glm::vec3( 5.5f, GROUND_Y,  5.5f),  -45.0f, 1.0f));
	tentInstances.push_back(placeObject(glm::vec3(-5.5f, GROUND_Y, -5.5f),  135.0f, 1.0f));
	tentInstances.push_back(placeObject(glm::vec3( 5.5f, GROUND_Y, -5.5f), -135.0f, 1.0f));

	// ---------- NORTH PATH (z < 0, from arch z=-30 to square), houses face the path ----------
	house01Instances.push_back(placeObject(glm::vec3(-7.0f, GROUND_Y, -14.0f),   90.0f, 1.0f));
	house02Instances.push_back(placeObject(glm::vec3(-7.0f, GROUND_Y, -22.0f),   90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 7.0f, GROUND_Y, -14.0f),  -90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 7.0f, GROUND_Y, -22.0f),  -90.0f, 1.0f));

	// ---------- SOUTH PATH (z > 0, from arch z=+30 to square) ----------
	house01Instances.push_back(placeObject(glm::vec3(-7.0f, GROUND_Y,  14.0f),   90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-7.0f, GROUND_Y,  22.0f),   90.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 7.0f, GROUND_Y,  14.0f),  -90.0f, 1.0f));
	house02Instances.push_back(placeObject(glm::vec3( 7.0f, GROUND_Y,  22.0f),  -90.0f, 1.0f));

	// ---------- WEST PATH (x < 0, from arch x=-30 to square) ----------
	house01Instances.push_back(placeObject(glm::vec3(-14.0f, GROUND_Y, -7.0f),    0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-22.0f, GROUND_Y, -7.0f),    0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-14.0f, GROUND_Y,  7.0f),  180.0f, 1.0f));
	house02Instances.push_back(placeObject(glm::vec3(-22.0f, GROUND_Y,  7.0f),  180.0f, 1.0f));

	// ---------- EAST PATH (x > 0, from arch x=+30 to square) ----------
	house01Instances.push_back(placeObject(glm::vec3( 14.0f, GROUND_Y, -7.0f),    0.0f, 1.0f));
	house02Instances.push_back(placeObject(glm::vec3( 22.0f, GROUND_Y, -7.0f),    0.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 14.0f, GROUND_Y,  7.0f),  180.0f, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 22.0f, GROUND_Y,  7.0f),  180.0f, 1.0f));

	// ---------- COURTYARD CORNER HOUSES (face the center) ----------
	house02Instances.push_back(placeObject(glm::vec3( 20.0f, GROUND_Y,  20.0f), -135.0f, 1.0f));
	house02Instances.push_back(placeObject(glm::vec3(-20.0f, GROUND_Y,  20.0f),  135.0f, 1.0f));
	house02Instances.push_back(placeObject(glm::vec3(-20.0f, GROUND_Y, -20.0f),   45.0f, 1.0f));
	house02Instances.push_back(placeObject(glm::vec3( 20.0f, GROUND_Y, -20.0f),  -45.0f, 1.0f));

	// ---------- VAPORATORS ----------
	// one in each courtyard
	vapInstances.push_back(placeObject(glm::vec3( 13.0f, GROUND_Y,  13.0f),   0.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3(-13.0f, GROUND_Y,  13.0f),  30.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3(-13.0f, GROUND_Y, -13.0f),  60.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3( 13.0f, GROUND_Y, -13.0f),  90.0f, 1.0f));
	// one inside each arch
	vapInstances.push_back(placeObject(glm::vec3(  4.5f, GROUND_Y,  26.5f),   0.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3( -4.5f, GROUND_Y, -26.5f),   0.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3( 26.5f, GROUND_Y,  -4.5f),   0.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3(-26.5f, GROUND_Y,   4.5f),   0.0f, 1.0f));

	// ---------- CRATES (pairs in the courtyards) ----------
	crate01Instances.push_back(placeObject(glm::vec3( 11.0f, GROUND_Y,  15.5f),  15.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3( 11.8f, GROUND_Y,  16.8f),  40.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-15.5f, GROUND_Y,  11.0f), -20.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-16.8f, GROUND_Y,  11.8f),  10.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-11.0f, GROUND_Y, -15.5f),  30.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-11.8f, GROUND_Y, -16.8f), -15.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3( 15.5f, GROUND_Y, -11.0f),  25.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3( 16.8f, GROUND_Y, -11.8f),  -5.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-5.5f - CRATE_W * 0.5f, GROUND_Y,           5.5f),  10.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-5.5f + CRATE_W * 0.5f, GROUND_Y,           5.5f), -15.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-5.5f,                  GROUND_Y + CRATE_H, 5.5f),  35.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3( 5.5f, GROUND_Y,            5.5f - CRATE_W * 0.5f),   5.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3( 5.5f, GROUND_Y,            5.5f + CRATE_W * 0.5f), -20.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3( 5.5f, GROUND_Y + CRATE_H,  5.5f),                  15.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-5.5f, GROUND_Y,           -5.5f - CRATE_W * 0.5f),  25.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-5.5f, GROUND_Y,           -5.5f + CRATE_W * 0.5f),   0.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-5.5f, GROUND_Y + CRATE_H, -5.5f),                  -30.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3( 5.5f - CRATE_W * 0.5f, GROUND_Y,           -5.5f), -10.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3( 5.5f + CRATE_W * 0.5f, GROUND_Y,           -5.5f),  20.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3( 5.5f,                  GROUND_Y + CRATE_H, -5.5f),  45.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3( -4.2f, GROUND_Y,            25.5f),   0.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3( -4.2f, GROUND_Y + CRATE_H,  25.5f),  20.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(  4.2f, GROUND_Y,           -25.5f),  10.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(  4.2f, GROUND_Y + CRATE_H, -25.5f), -15.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3( 25.5f, GROUND_Y,             4.2f),  -5.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3( 25.5f, GROUND_Y + CRATE_H,   4.2f),  30.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-25.5f, GROUND_Y,            -4.2f),  15.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-25.5f, GROUND_Y + CRATE_H,  -4.2f), -10.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(24.5f - CRATE_W,        GROUND_Y,                24.5f),   0.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(24.5f,                  GROUND_Y,                24.5f),   5.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(24.5f + CRATE_W,        GROUND_Y,                24.5f),  -5.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(24.5f - CRATE_W, GROUND_Y + CRATE_H,      24.5f),  10.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(24.5f + CRATE_W, GROUND_Y + CRATE_H,      24.5f),  -8.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(24.5f,                  GROUND_Y + CRATE_H, 24.5f),  25.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-24.5f, GROUND_Y,                -24.5f - CRATE_W),         0.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-24.5f, GROUND_Y,                -24.5f),                   8.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-24.5f, GROUND_Y,                -24.5f + CRATE_W),        -6.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-24.5f, GROUND_Y + CRATE_H,      -24.5f - CRATE_W), 12.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-24.5f, GROUND_Y + CRATE_H,      -24.5f + CRATE_W), -4.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-24.5f, GROUND_Y + CRATE_H, -24.5f),                 -20.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(  4.0f, GROUND_Y,            10.5f),  10.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(  4.0f, GROUND_Y + CRATE_H,  10.5f), -12.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3( -4.0f, GROUND_Y,           -10.5f),  -5.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3( -4.0f, GROUND_Y + CRATE_H, -10.5f),  20.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3( 10.5f, GROUND_Y,            -4.0f),  15.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3( 10.5f, GROUND_Y + CRATE_H,  -4.0f), -10.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-10.5f, GROUND_Y,             4.0f),   0.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-10.5f, GROUND_Y + CRATE_H,   4.0f),  25.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(15.5f,           GROUND_Y,           11.0f),             0.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(15.5f + CRATE_W, GROUND_Y,           11.0f),             8.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(15.5f,           GROUND_Y,           11.0f + CRATE_W),  -6.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(15.5f,           GROUND_Y + CRATE_H, 11.0f),            30.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-11.0f,           GROUND_Y,           15.5f),            5.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-11.0f - CRATE_W, GROUND_Y,           15.5f),          -10.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-11.0f,           GROUND_Y,           15.5f + CRATE_W), 12.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-11.0f,           GROUND_Y + CRATE_H, 15.5f),          -25.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-15.5f,           GROUND_Y,           -11.0f),            -8.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-15.5f - CRATE_W, GROUND_Y,           -11.0f),             4.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-15.5f,           GROUND_Y,           -11.0f - CRATE_W),  15.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-15.5f,           GROUND_Y + CRATE_H, -11.0f),           -35.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(11.0f,           GROUND_Y,           -15.5f),             -4.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(11.0f + CRATE_W, GROUND_Y,           -15.5f),             10.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(11.0f,           GROUND_Y,           -15.5f - CRATE_W),   -9.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(11.0f,           GROUND_Y + CRATE_H, -15.5f),             20.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(25.5f, GROUND_Y,           13.0f - CRATE_W),   0.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(25.5f, GROUND_Y,           13.0f),             4.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(25.5f, GROUND_Y,           13.0f + CRATE_W),  -3.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(25.5f, GROUND_Y + CRATE_H, 13.0f - CRATE_W * 0.5f), 18.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-13.0f - CRATE_W, GROUND_Y,           25.5f),  -2.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-13.0f,           GROUND_Y,           25.5f),   6.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-13.0f + CRATE_W, GROUND_Y,           25.5f),   0.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-13.0f + CRATE_W * 0.5f, GROUND_Y + CRATE_H, 25.5f), -22.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-25.5f, GROUND_Y,           -13.0f - CRATE_W),   3.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-25.5f, GROUND_Y,           -13.0f),            -5.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-25.5f, GROUND_Y,           -13.0f + CRATE_W),   7.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-25.5f, GROUND_Y + CRATE_H, -13.0f + CRATE_W * 0.5f), 28.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(13.0f - CRATE_W, GROUND_Y,           -25.5f),   5.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(13.0f,           GROUND_Y,           -25.5f),  -4.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(13.0f + CRATE_W, GROUND_Y,           -25.5f),   2.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(13.0f - CRATE_W * 0.5f, GROUND_Y + CRATE_H, -25.5f), -15.0f, 1.0f));

	// ---------- PROPS (path edges + courtyard corners) ----------
	prop01Instances.push_back(placeObject(glm::vec3(  3.8f, GROUND_Y,  18.0f),  20.0f, 1.0f));
	prop02Instances.push_back(placeObject(glm::vec3( 18.0f, GROUND_Y,   3.8f),  90.0f, 1.0f));
	prop03Instances.push_back(placeObject(glm::vec3( -3.8f, GROUND_Y,  18.0f),  45.0f, 1.0f));
	prop04Instances.push_back(placeObject(glm::vec3(-18.0f, GROUND_Y,   3.8f), -60.0f, 1.0f));
	prop05Instances.push_back(placeObject(glm::vec3( -3.8f, GROUND_Y, -18.0f),   0.0f, 1.0f));
	prop01Instances.push_back(placeObject(glm::vec3(-18.0f, GROUND_Y,  -3.8f), -30.0f, 1.0f));
	prop02Instances.push_back(placeObject(glm::vec3(  3.8f, GROUND_Y, -18.0f),   0.0f, 1.0f));
	prop04Instances.push_back(placeObject(glm::vec3( 18.0f, GROUND_Y,  -3.8f),  15.0f, 1.0f));
	prop03Instances.push_back(placeObject(glm::vec3( 25.0f, GROUND_Y, -25.0f),   0.0f, 1.0f));
	prop05Instances.push_back(placeObject(glm::vec3(-25.0f, GROUND_Y,  25.0f),  30.0f, 1.0f));
}