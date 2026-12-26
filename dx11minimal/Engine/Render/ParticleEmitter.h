#ifndef _PARTICLE_EMITTER_H_
#define _PARTICLE_EMITTER_H_

#include "../ECS_Base/component.h"
#include "../Render/renderCompress.h"
#include "../dx11.h"


enum class EmitDirection
{
	Front,
	Back,
	Right,
	Left,
	Up,
	Bottom
};


struct ParticleEmitter : Component
{
	int vShader = 21;
	int gShader = 0;
	int pShader = 21;

	std::pair<float, float> size = {1.0f, 1.0f};
	point3d color = point3d(1.0f, 1.0f, 1.0f);
	std::pair<float, float> opacity = {1.0f, 0.0f};

	EmitDirection emitDirection = EmitDirection::Front;
	std::pair<float, float> spread = { 0.0f, 0.0f };
	std::pair<float, float> speed = { 10.0f, 0.0f };

	float rate = 10.0f;
	DWORD lifetime = 1000;

	bool isHeapEmit = false;
	int heapEmitRepeats = -1;
	DWORD heapEmitInterval = 1000;

	bool isReverse = false;
	bool useWorldSpace = true;

	RenderCompress compress = RenderCompress::none;

	// Technical fields //

	double lastEmitTime = timer::currentTime;
	int heapCount = 0;
	std::vector<XMFLOAT4X4> particles;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(ParticleEmitter,
	active,
	vShader,
	gShader,
	pShader,
	size,
	color,
	opacity,
	emitDirection,
	spread,
	speed,
	rate,
	lifetime,
	isHeapEmit,
	heapEmitRepeats,
	heapEmitInterval,
	isReverse,
	useWorldSpace,
	compress)

#endif