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

// shader uniform locations
GLint modelLoc;
GLint viewLoc;
GLint projectionLoc;
GLint normalMatrixLoc;
GLint lightDirLoc;
GLint lightColorLoc;

// camera
gps::Camera myCamera(
    glm::vec3(0.0f, 0.0f, 3.0f),
    glm::vec3(0.0f, 0.0f, -10.0f),
    glm::vec3(0.0f, 1.0f, 0.0f));

GLfloat cameraSpeed = 0.1f;
float pitch = 0, yaw = 0;
double lastX = 512.0, lastY = 384.0;
bool firstMouse = true, moved;

GLboolean pressedKeys[1024];

// shaders
gps::Shader myBasicShader;

// skybox
gps::SkyBox skybox;
gps::Shader skyboxShader;

// ground
gps::Model3D ground;
glm::mat4 groundModel;
GLint texTilingLoc;


gps::Model3D arch, crate01, crate02, house01, house02, prop01, prop02, prop03, prop04, prop05, tent, tower01, tower02, vap, sandcrawler,
			 stardestroyer, tiefighter, falcon, r2d2;
std::vector<glm::mat4>  archInstances, crate01Instances, crate02Instances, house01Instances, house02Instances, prop01Instances,
						prop02Instances, prop03Instances, prop04Instances, prop05Instances, tentInstances, tower01Instances,
						tower02Instances, vapInstances, sandcrawlerInstances, sdInstances, tfInstances, mfInstances, r2d2Instance;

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
	//TODO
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
		myCamera.move(gps::MOVE_FORWARD, cameraSpeed);
		moved = true;
	}

	if (pressedKeys[GLFW_KEY_S]) {
		myCamera.move(gps::MOVE_BACKWARD, cameraSpeed);
		moved = true;
	}

	if (pressedKeys[GLFW_KEY_A]) {
		myCamera.move(gps::MOVE_LEFT, cameraSpeed);
		moved = true;
	}

	if (pressedKeys[GLFW_KEY_D]) {
		myCamera.move(gps::MOVE_RIGHT, cameraSpeed);
		moved = true;
	}

	if (pitch != 0.0f || yaw != 0.0f) {
		myCamera.rotate(pitch, yaw);
		pitch = 0.0f;
		yaw = 0.0f;
		moved = true;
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
}

void setWindowCallbacks() {
	glfwSetWindowSizeCallback(myWindow.getWindow(), windowResizeCallback);
    glfwSetKeyCallback(myWindow.getWindow(), keyboardCallback);
    glfwSetCursorPosCallback(myWindow.getWindow(), mouseCallback);
}

void initOpenGLState() {
	glClearColor(0.7f, 0.7f, 0.7f, 1.0f);
	glViewport(0, 0, myWindow.getWindowDimensions().width, myWindow.getWindowDimensions().height);
    glEnable(GL_FRAMEBUFFER_SRGB);
	glEnable(GL_DEPTH_TEST); // enable depth-testing
	glDepthFunc(GL_LESS); // depth-testing interprets a smaller value as "closer"
	glEnable(GL_CULL_FACE); // cull face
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
}

void initShaders() {
	myBasicShader.loadShader(
        "shaders/basic.vert",
        "shaders/basic.frag");

	skyboxShader.loadShader(
		"shaders/skyboxShader.vert",
		"shaders/skyboxShader.frag");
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

    // create model matrix
	modelLoc = glGetUniformLocation(myBasicShader.shaderProgram, "model");

	// get view matrix for current camera
	view = myCamera.getViewMatrix();
	viewLoc = glGetUniformLocation(myBasicShader.shaderProgram, "view");
	// send view matrix to shader
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    // compute normal matrix
	normalMatrixLoc = glGetUniformLocation(myBasicShader.shaderProgram, "normalMatrix");

	// create projection matrix
	projection = glm::perspective(glm::radians(45.0f),
                               (float)myWindow.getWindowDimensions().width / (float) myWindow.getWindowDimensions().height,
                               0.1f, 500.0f);
	projectionLoc = glGetUniformLocation(myBasicShader.shaderProgram, "projection");
	// send projection matrix to shader
	glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));	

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

	// TODO: instantiate objects (place later in another file)
	const float GROUND_Y = -1.5f;

	// Door direction. If ALL doors face the wrong way, change DOOR to 90, 180 or 270.
	const float DOOR = 0.0f;
	const float FACE_START = DOOR + 0.0f;    // door toward the start arch (+z)
	const float FACE_END   = DOOR + 180.0f;  // door toward the end arch   (-z)
	const float FACE_RIGHT = DOOR + 90.0f;   // door toward +x
	const float FACE_LEFT  = DOOR - 90.0f;   // door toward -x

	// sandcrawler
	sandcrawlerInstances.push_back(placeObject(glm::vec3(0.0, GROUND_Y, 60),125.0f,1.0f));
	sdInstances.push_back(placeObject(glm::vec3(-50.0, 60, 120), -45.0f, 0.05f));
	sdInstances.push_back(placeObject(glm::vec3(0.0, 100, 80), -65.0f, 0.05f));
	tfInstances.push_back(placeObject(glm::vec3(0.0, 30, 5),0.0f, 1.0f));
	mfInstances.push_back(placeObject(glm::vec3(-50.0, 1, 30),0.0f, 0.5f));
	r2d2Instance.push_back(placeObject(glm::vec3(0.0, GROUND_Y, 0),0.0f, 1.0f));

	// ---------- ARCHES: start and end of the main street ----------
	archInstances.push_back(placeObject(glm::vec3(0.0f, GROUND_Y,  -3.0f), 0.0f, 1.0f));
	archInstances.push_back(placeObject(glm::vec3(0.0f, GROUND_Y, -52.0f), 0.0f, 1.0f));

	// ---------- TOWERS ----------
	tower01Instances.push_back(placeObject(glm::vec3(-29.0f, GROUND_Y,  -5.0f),  0.0f, 1.0f));
	tower02Instances.push_back(placeObject(glm::vec3( 29.0f, GROUND_Y, -51.0f), 30.0f, 1.0f));
	tower01Instances.push_back(placeObject(glm::vec3(  0.0f, GROUND_Y, -66.0f),  0.0f, 1.0f));   // seen through Arch 2

	// ---------- HOUSES next to Arch 1 ----------
	house01Instances.push_back(placeObject(glm::vec3(-8.0f, GROUND_Y, -4.0f), FACE_END, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3( 8.0f, GROUND_Y, -4.0f), FACE_END, 1.0f));

	// ---------- INNER BLOCK: front-left ----------
	house01Instances.push_back(placeObject(glm::vec3( -6.5f, GROUND_Y, -15.5f), FACE_RIGHT, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-13.5f, GROUND_Y, -15.5f), FACE_START, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-13.5f, GROUND_Y, -21.5f), FACE_END,   1.0f));

	// ---------- INNER BLOCK: front-right ----------
	house01Instances.push_back(placeObject(glm::vec3( 6.5f, GROUND_Y, -15.5f), FACE_LEFT,  1.0f));
	house02Instances.push_back(placeObject(glm::vec3(13.5f, GROUND_Y, -15.5f), FACE_START, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(13.5f, GROUND_Y, -21.5f), FACE_END,   1.0f));

	// ---------- INNER BLOCK: back-left ----------
	house01Instances.push_back(placeObject(glm::vec3( -6.5f, GROUND_Y, -40.5f), FACE_RIGHT, 1.0f));
	house02Instances.push_back(placeObject(glm::vec3(-13.5f, GROUND_Y, -40.5f), FACE_END,   1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-13.5f, GROUND_Y, -34.5f), FACE_START, 1.0f));

	// ---------- INNER BLOCK: back-right ----------
	house01Instances.push_back(placeObject(glm::vec3( 6.5f, GROUND_Y, -40.5f), FACE_LEFT,  1.0f));
	house02Instances.push_back(placeObject(glm::vec3(13.5f, GROUND_Y, -40.5f), FACE_END,   1.0f));
	house01Instances.push_back(placeObject(glm::vec3(13.5f, GROUND_Y, -34.5f), FACE_START, 1.0f));

	// ---------- OUTER LEFT (outside the ring street) ----------
	house01Instances.push_back(placeObject(glm::vec3(-26.5f, GROUND_Y, -14.0f), FACE_RIGHT, 1.0f));
	house02Instances.push_back(placeObject(glm::vec3(-26.5f, GROUND_Y, -20.0f), FACE_RIGHT, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-26.5f, GROUND_Y, -36.0f), FACE_RIGHT, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(-26.5f, GROUND_Y, -42.0f), FACE_RIGHT, 1.0f));

	// ---------- OUTER RIGHT ----------
	house01Instances.push_back(placeObject(glm::vec3(26.5f, GROUND_Y, -14.0f), FACE_LEFT, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(26.5f, GROUND_Y, -20.0f), FACE_LEFT, 1.0f));
	house02Instances.push_back(placeObject(glm::vec3(26.5f, GROUND_Y, -36.0f), FACE_LEFT, 1.0f));
	house01Instances.push_back(placeObject(glm::vec3(26.5f, GROUND_Y, -42.0f), FACE_LEFT, 1.0f));

	// ---------- HOUSES next to Arch 2 ----------
	house01Instances.push_back(placeObject(glm::vec3(-8.0f, GROUND_Y, -52.5f), FACE_START, 1.0f));
	house02Instances.push_back(placeObject(glm::vec3( 8.0f, GROUND_Y, -52.5f), FACE_START, 1.0f));

	// ---------- MARKET PLAZA (center of town) ----------
	tentInstances.push_back(placeObject(glm::vec3(-4.5f, GROUND_Y, -23.5f),   45.0f, 1.0f));
	tentInstances.push_back(placeObject(glm::vec3( 4.5f, GROUND_Y, -23.5f),  -45.0f, 1.0f));
	tentInstances.push_back(placeObject(glm::vec3(-4.5f, GROUND_Y, -32.5f),  135.0f, 1.0f));
	tentInstances.push_back(placeObject(glm::vec3( 4.5f, GROUND_Y, -32.5f), -135.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3(  0.0f, GROUND_Y, -28.0f),    0.0f, 1.0f));            // centerpiece

	// ---------- VAPORATORS ----------
	vapInstances.push_back(placeObject(glm::vec3(  9.0f, GROUND_Y, -22.5f), 0.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3( -9.0f, GROUND_Y, -33.5f), 0.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3(-16.5f, GROUND_Y, -19.0f), 0.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3( 16.5f, GROUND_Y, -37.5f), 0.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3(-23.6f, GROUND_Y, -17.0f), 0.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3( 23.6f, GROUND_Y, -39.0f), 0.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3(  4.6f, GROUND_Y,  -6.5f), 0.0f, 1.0f));
	vapInstances.push_back(placeObject(glm::vec3( -4.6f, GROUND_Y, -49.5f), 0.0f, 1.0f));

	// ---------- CRATES ----------
	crate01Instances.push_back(placeObject(glm::vec3( -6.6f, GROUND_Y, -21.8f),  15.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3( -7.4f, GROUND_Y, -22.9f),  40.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(  6.6f, GROUND_Y, -34.2f), -20.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(  7.3f, GROUND_Y, -33.2f),  10.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3(-23.6f, GROUND_Y, -43.5f),  30.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3( 23.6f, GROUND_Y, -15.5f), -15.0f, 1.0f));
	crate02Instances.push_back(placeObject(glm::vec3(-16.5f, GROUND_Y, -38.0f),  25.0f, 1.0f));
	crate01Instances.push_back(placeObject(glm::vec3( 16.5f, GROUND_Y, -17.5f),  -5.0f, 1.0f));

	// ---------- PROPS (street edges) ----------
	prop01Instances.push_back(placeObject(glm::vec3(  3.6f, GROUND_Y, -19.0f),  20.0f, 1.0f));
	prop01Instances.push_back(placeObject(glm::vec3( -3.6f, GROUND_Y, -42.5f), -30.0f, 1.0f));
	prop02Instances.push_back(placeObject(glm::vec3( -3.6f, GROUND_Y, -14.0f),   0.0f, 1.0f));
	prop02Instances.push_back(placeObject(glm::vec3( 16.6f, GROUND_Y, -24.0f),  90.0f, 1.0f));
	prop03Instances.push_back(placeObject(glm::vec3(-16.6f, GROUND_Y, -32.0f),  45.0f, 1.0f));
	prop03Instances.push_back(placeObject(glm::vec3(  3.6f, GROUND_Y, -38.0f),   0.0f, 1.0f));
	prop04Instances.push_back(placeObject(glm::vec3(-10.0f, GROUND_Y, -24.4f), -60.0f, 1.0f));
	prop04Instances.push_back(placeObject(glm::vec3( 23.6f, GROUND_Y, -24.0f),  15.0f, 1.0f));
	prop05Instances.push_back(placeObject(glm::vec3(-23.6f, GROUND_Y, -33.0f),   0.0f, 1.0f));
	prop05Instances.push_back(placeObject(glm::vec3( 10.0f, GROUND_Y, -31.6f),  30.0f, 1.0f));
}


void renderObject(gps::Shader& shader, gps::Model3D& object, const glm::mat4& modelMatrix, float texTiling = 1.0f) {
	shader.useShaderProgram();

	glm::mat3 normalMatrix = glm::mat3(glm::inverseTranspose(view * modelMatrix));

	glUniform1f(texTilingLoc, texTiling);
	glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(modelMatrix));
	glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

	object.Draw(shader);
}

void renderScene() {
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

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
    setWindowCallbacks();

	glCheckError();
	// application loop
	while (!glfwWindowShouldClose(myWindow.getWindow())) {
        processMovement();
	    renderScene();

		glfwPollEvents();
		glfwSwapBuffers(myWindow.getWindow());

		glCheckError();
	}

	cleanup();

    return EXIT_SUCCESS;
}
