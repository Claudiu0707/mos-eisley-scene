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
bool firstMouse = true;

GLboolean pressedKeys[1024];

// models
gps::Model3D teapot;
GLfloat angle;

// shaders
gps::Shader myBasicShader;

// skybox
gps::SkyBox skybox;
gps::Shader skyboxShader;

// ground
gps::Model3D ground;
glm::mat4 groundModel;
glm::mat3 groundNormalMatrix;
GLint texTilingLoc;

// house 01
gps::Model3D house_01;
std::vector<glm::mat4> house01Instances;
// house 02
gps::Model3D house_02;
std::vector<glm::mat4> house02Instances;
// arch
gps::Model3D arch;
std::vector<glm::mat4> archInstances;
//tower 01
gps::Model3D tower_01;
std::vector<glm::mat4> tower_01Instances;
//tower 02
gps::Model3D tower_02;
std::vector<glm::mat4> tower_02Instances;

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

	if (key == GLFW_KEY_LEFT_SHIFT && action == GLFW_PRESS) {
		cameraSpeed = 0.2f;
	} else {
		cameraSpeed = 0.1f;
	}

	if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS) {
            pressedKeys[key] = true;
        } else if (action == GLFW_RELEASE) {
            pressedKeys[key] = false;
        }
    }
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
	if (firstMouse) {
	lastX = xpos;
	lastY = ypos;
	firstMouse = false;
}
	double xoffset = lastX - xpos;
	double yoffset = lastY - ypos;
	lastX = xpos;
	lastY = ypos;

	const float sensitivity = 0.003f;
	yaw += xoffset * sensitivity;
	pitch += yoffset * sensitivity;

	// prevent gimbal lock
	if (pitch > 1.57f) pitch = 1.57f;
	else if (pitch < -1.57f) pitch = -1.57f;;
}

void processMovement() {
	if (pressedKeys[GLFW_KEY_W]) {
		myCamera.move(gps::MOVE_FORWARD, cameraSpeed);
		//update view matrix
        view = myCamera.getViewMatrix();
        myBasicShader.useShaderProgram();
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
        // compute normal matrix for teapot
        normalMatrix = glm::mat3(glm::inverseTranspose(view*model));
	}

	if (pressedKeys[GLFW_KEY_S]) {
		myCamera.move(gps::MOVE_BACKWARD, cameraSpeed);
        //update view matrix
        view = myCamera.getViewMatrix();
        myBasicShader.useShaderProgram();
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
        // compute normal matrix for teapot
        normalMatrix = glm::mat3(glm::inverseTranspose(view*model));
	}

	if (pressedKeys[GLFW_KEY_A]) {
		myCamera.move(gps::MOVE_LEFT, cameraSpeed);
        //update view matrix
        view = myCamera.getViewMatrix();
        myBasicShader.useShaderProgram();
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
        // compute normal matrix for teapot
        normalMatrix = glm::mat3(glm::inverseTranspose(view*model));
	}

	if (pressedKeys[GLFW_KEY_D]) {
		myCamera.move(gps::MOVE_RIGHT, cameraSpeed);
        //update view matrix
        view = myCamera.getViewMatrix();
        myBasicShader.useShaderProgram();
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
        // compute normal matrix for teapot
        normalMatrix = glm::mat3(glm::inverseTranspose(view*model));
	}

    if (pressedKeys[GLFW_KEY_Q]) {
        angle -= 1.0f;
        // update model matrix for teapot
        model = glm::rotate(glm::mat4(1.0f), glm::radians(angle), glm::vec3(0, 1, 0));
        // update normal matrix for teapot
        normalMatrix = glm::mat3(glm::inverseTranspose(view*model));
    }

    if (pressedKeys[GLFW_KEY_E]) {
        angle += 1.0f;
        // update model matrix for teapot
        model = glm::rotate(glm::mat4(1.0f), glm::radians(angle), glm::vec3(0, 1, 0));
        // update normal matrix for teapot
        normalMatrix = glm::mat3(glm::inverseTranspose(view*model));
    }

	if (pitch != 0.0f || yaw != 0.0f) {
		myCamera.rotate(pitch, yaw);
		pitch = 0.0f;
		yaw = 0.0f;
		view = myCamera.getViewMatrix();
		normalMatrix = glm::mat3(glm::inverseTranspose(view*model));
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
    teapot.LoadModel("models/teapot/teapot20segUT.obj");
	ground.LoadModel("objects/ground/ground.obj");
	house_01.LoadModel("objects/house_01/house.obj");
	house_02.LoadModel("objects/house_02/house.obj");
	arch.LoadModel("objects/arch/arch.obj");
	tower_01.LoadModel("objects/tower_01/tower.obj");
	tower_02.LoadModel("objects/tower_02/tower.obj");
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

glm::mat4 placeHouse(glm::vec3 pos, float rotationDeg = 0.0f, float scale = 1.0f) {
	glm::mat4 m = glm::translate(glm::mat4(1.0f), pos);
	m = glm::rotate(m, glm::radians(rotationDeg), glm::vec3(0.0f, 1.0f, 0.0f));
	m = glm::scale(m, glm::vec3(scale));
	return m;
}

void initUniforms() {
	myBasicShader.useShaderProgram();

    // create model matrix for teapot
    model = glm::rotate(glm::mat4(1.0f), glm::radians(angle), glm::vec3(0.0f, 1.0f, 0.0f));
	modelLoc = glGetUniformLocation(myBasicShader.shaderProgram, "model");

	// get view matrix for current camera
	view = myCamera.getViewMatrix();
	viewLoc = glGetUniformLocation(myBasicShader.shaderProgram, "view");
	// send view matrix to shader
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));

    // compute normal matrix for teapot
    normalMatrix = glm::mat3(glm::inverseTranspose(view*model));
	normalMatrixLoc = glGetUniformLocation(myBasicShader.shaderProgram, "normalMatrix");

	// create projection matrix
	projection = glm::perspective(glm::radians(45.0f),
                               (float)myWindow.getWindowDimensions().width / (float)myWindow.getWindowDimensions().height,
                               0.1f, 500.0f);
	projectionLoc = glGetUniformLocation(myBasicShader.shaderProgram, "projection");
	// send projection matrix to shader
	glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));	

	//set the light direction (direction towards the light)
	lightDir = glm::vec3(0.0f, 1.0f, 1.0f);
	lightDirLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightDir");
	// send light dir to shader
	glUniform3fv(lightDirLoc, 1, glm::value_ptr(lightDir));

	//set light color
	lightColor = glm::vec3(1.0f, 0.91f, 0.722f); //orange-ish light
	lightColorLoc = glGetUniformLocation(myBasicShader.shaderProgram, "lightColor");
	// send light color to shader
	glUniform3fv(lightColorLoc, 1, glm::value_ptr(lightColor));

	// set ground position
	groundModel = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -1.5f, 0.0f));
	groundModel = glm::scale(groundModel, glm::vec3(10.0f, 1.0f, 10.0f));
	texTilingLoc = glGetUniformLocation(myBasicShader.shaderProgram, "texTiling");

	// // Arches at the beginning and end of the alley
	archInstances.push_back(placeHouse(glm::vec3(0.0f, 3.70f, -30.0f)));
	// archInstances.push_back(placeHouse(glm::vec3(0.0f, 3.70f, 0.0f)));

	// Left side (-X), alternating house01 and house02
	house01Instances.push_back(placeHouse(glm::vec3(0.0f, -1.5f, -4.0f),  90.0f));
	house02Instances.push_back(placeHouse(glm::vec3(0.0f, -1.5f, -13.0f),  90.0f));
	house01Instances.push_back(placeHouse(glm::vec3(0.0f, -1.5f, -20.0f),  90.0f));
	house02Instances.push_back(placeHouse(glm::vec3(0.0f, -1.5f, -27.0f),  90.0f));
	tower_02Instances.push_back(placeHouse(glm::vec3(12.0f, -1.5f, -8.0f), 45.0f));

	// Right side (+X), alternating house02 and house01 for variety
	//house01Instances.push_back(placeHouse(glm::vec3(25.0f, -1.5f, -5.0f), -90.0f));
	house02Instances.push_back(placeHouse(glm::vec3(20.0f, -1.5f, -13.0f), -90.0f));
	house02Instances.push_back(placeHouse(glm::vec3(22.0f, -1.5f, -20.0f), 180.0f));
	house01Instances.push_back(placeHouse(glm::vec3(20.0f, -1.5f, -16.0f), -90.0f));
	tower_01Instances.push_back(placeHouse(glm::vec3(25.0f, -1.7f, 2.0f), -90.0f));
}


void renderObject(gps::Shader& shader, gps::Model3D& object,
				  const glm::mat4& modelMatrix, float texTiling = 1.0f) {
	shader.useShaderProgram();
	glUniform1f(texTilingLoc, texTiling);

	glm::mat3 objNormalMatrix = glm::mat3(glm::inverseTranspose(view * modelMatrix));

	glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(modelMatrix));
	glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(objNormalMatrix));

	object.Draw(shader);
}

void renderScene() {
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	// renderObject(myBasicShader, teapot, model, 1.0f);
	renderObject(myBasicShader, ground, groundModel, 50.0f);

	for (const glm::mat4& houseMatrix : house01Instances) {
		renderObject(myBasicShader, house_01, houseMatrix, 1.0f);
	}
	for (const glm::mat4& houseMatrix : house02Instances) {
		renderObject(myBasicShader, house_02, houseMatrix, 1.0f);
	}

	for (const glm::mat4& archMatrix : archInstances) {
		renderObject(myBasicShader, arch, archMatrix, 1.0f);
	}

	for (const glm::mat4& towerMatrix : tower_01Instances) {
		renderObject(myBasicShader, tower_01, towerMatrix, 1.0f);
	}

	for (const glm::mat4& towerMatrix : tower_02Instances) {
		renderObject(myBasicShader, tower_02, towerMatrix, 1.0f);
	}

	skybox.Draw(skyboxShader, view, projection);
}

void cleanup() {
    myWindow.Delete();
    //cleanup code for your own data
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
