#include "Camera.hpp"

namespace gps {

    //Camera constructor
    Camera::Camera(glm::vec3 cameraPosition1, glm::vec3 cameraTarget1, glm::vec3 cameraUp1) {
        cameraPosition       = cameraPosition1;
        cameraTarget         = cameraTarget1;
        cameraUpDirection    = cameraUp1;
        cameraFrontDirection = glm::normalize(cameraTarget - cameraPosition);
        cameraRightDirection = glm::normalize(glm::cross(cameraFrontDirection, cameraUpDirection));
    }

    //return the view matrix, using the glm::lookAt() function
    glm::mat4 Camera::getViewMatrix() {
        return glm::lookAt(cameraPosition, cameraTarget, cameraUpDirection);
    }

    //update the camera internal parameters following a camera move event
    void Camera::move(MOVE_DIRECTION direction, float speed) {
        switch (direction) {
            case MOVE_FORWARD:
                cameraPosition += cameraFrontDirection * speed;
                cameraTarget   += cameraFrontDirection * speed;
                break;
            case MOVE_BACKWARD:
                cameraPosition += cameraFrontDirection * -speed;
                cameraTarget   += cameraFrontDirection * speed;
                break;
            case MOVE_LEFT:
                cameraPosition += cameraRightDirection * -speed;
                cameraTarget   += cameraRightDirection * -speed;
                break;
            case MOVE_RIGHT:
                cameraPosition += cameraRightDirection * speed;
                cameraTarget   += cameraRightDirection * speed;
                break;
        }
    }

    //update the camera internal parameters following a camera rotate event
    //yaw   - camera rotation around the y axis
    //pitch - camera rotation around the x axis
    void Camera::rotate(float pitch, float yaw) {
        // construct the rotation matrix around the y-axis (yaw camera movement) and compute the new front direction and right direction
        glm::mat4 yawMat = glm::rotate(glm::mat4(1.0f), yaw, glm::vec3(0.0f, 1.0f, 0.0f));
        glm::vec3 front = yawMat * glm::vec4(cameraFrontDirection, 1.0f);
        glm::vec3 right = glm::cross(front, glm::vec3(0.0f, 1.0f, 0.0f));

        // construct the rotation matrix around the x-axis (pitch camera movement) and compute the new front direction
        glm::mat4 pitchMat = glm::rotate(glm::mat4(1.0f), pitch, right);
        front = pitchMat * glm::vec4(front, 1.0f);

        // update camera frame
        cameraFrontDirection = front;
        cameraRightDirection = glm::cross(cameraFrontDirection, glm::vec3(0.0f, 1.0f, 0.0f));
        cameraUpDirection    = glm::cross(cameraFrontDirection, -cameraRightDirection);
        cameraTarget         = cameraPosition + cameraFrontDirection;
    }
}