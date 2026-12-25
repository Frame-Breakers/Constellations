#include "cameraclass.h"
#include "../../GlobalConfigs.h"

CameraClass::CameraClass()
{
}

CameraClass::CameraClass(const CameraClass& other)
{
}


CameraClass::~CameraClass()
{
}


void CameraClass::Initialize()
{
	frustum = Singleton::GetInstance<FrustumClass>();

	position = point3d();
	rotationMatrix = XMMatrixIdentity();

	WindowClass* window = Singleton::GetInstance<WindowClass>();
	iaspect = window->iaspect;

	distance = DEFAULT_CAMERA_DISTANCE;
	SetFov(DEFAULT_FOV);
}


void CameraClass::SetMatrixRotation(XMMATRIX Matrix)
{
	rotationMatrix = Matrix;
}


void CameraClass::AddMatrixRotation(XMMATRIX Matrix)
{
	XMMATRIX result = Matrix * rotationMatrix;
	rotationMatrix = result;
}


void CameraClass::AddVectorRotation(point3d vector = point3d(0, 1, 0), float w = 0.0f)
{
	XMVECTOR addRotation = XMQuaternionRotationAxis(vector.toXMVector(), w * RAD);
	AddMatrixRotation(XMMatrixRotationQuaternion(addRotation));
}


void CameraClass::SetFov(float FoV)
{
	fov = FoV;
	UpdateProjectionMatrix();
}


XMMATRIX CameraClass::GetMatrixRotation()
{
	return rotationMatrix;
}


void CameraClass::Render()
{
#ifdef _EDITOR
	iaspect = ConstBuf::frame.aspect.y;
	UpdateProjectionMatrix();
#endif

	XMFLOAT3 up, pos, lookAt;
	XMVECTOR upVector, positionVector, lookAtVector;


	// Setup the vector that points upwards.
	up.x = 0.0f;
	up.y = 1.0f;
	up.z = 0.0f;

	// Load it into a XMVECTOR structure.
	upVector = XMLoadFloat3(&up);

	// Setup the position of the camera in the world.
	pos = XMFLOAT3(position.x, position.y, position.z);

	// Load it into a XMVECTOR structure.
	positionVector = XMLoadFloat3(&pos);

	// Setup where the camera is looking by default.
	lookAt.x = 0.0f;
	lookAt.y = 0.0f;
	lookAt.z = 1.0f;

	// Load it into a XMVECTOR structure.
	lookAtVector = XMLoadFloat3(&lookAt);

	// Set the yaw (Y axis), pitch (X axis), and roll (Z axis) rotations in radians.
	/*pitch = m_rotationx * rad;
	yaw = m_rotationy * rad;
	roll = m_rotationz * rad;*/

	// Create the rotation matrix from the yaw, pitch, and roll values.
	//rotationMatrix = XMMatrixRotationRollPitchYaw(pitch, yaw, roll);
	//rotationMatrix = XMMatrixRotationQuaternion(qRotation);

	// Transform the lookAt and up vector by the rotation matrix so the view is correctly rotated at the origin.
	lookAtVector = XMVector3TransformCoord(lookAtVector, rotationMatrix);
	upVector = XMVector3TransformCoord(upVector, rotationMatrix);

	// Translate the rotated camera position to the location of the viewer.
	lookAtVector = XMVectorAdd(positionVector, lookAtVector);

	// Finally create the view matrix from the three updated vectors.
	viewMatrix = XMMatrixLookAtLH(positionVector, lookAtVector, upVector);

	ConstBuf::camera.view = XMMatrixTranspose(viewMatrix);
	ConstBuf::camera.cPos = XMFLOAT4(position.x, position.y, position.z, fov);

	ConstBuf::UpdateCamera();
	ConstBuf::ConstToVertex(3);
	ConstBuf::ConstToGeometry(3);
	ConstBuf::ConstToPixel(3);

	frustum->ConstructFrustum(viewMatrix, projectionMatrix, SCREEN_DEPTH);
}


XMMATRIX CameraClass::GetViewMatrix()
{
	return viewMatrix;
}


XMMATRIX CameraClass::GetProjectionMatrix()
{
	return projectionMatrix;
}


float CameraClass::GetFov()
{
	return fov;
}


void CameraClass::UpdateProjectionMatrix()
{
	projectionMatrix = XMMatrixPerspectiveFovLH(
		degreesToRadians(fov),
		iaspect,
		SCREEN_NEAR,
		SCREEN_DEPTH
	);

	ConstBuf::camera.proj = XMMatrixTranspose(projectionMatrix);
}