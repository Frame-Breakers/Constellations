#ifndef _BUTTON_H_
#define _BUTTON_H_

#include "../ECS_Base/component.h"
#include "cornerType.h"

struct Button : Component
{
	point3d color = point3d(1, 1, 1);
	point3d clickColor = point3d(1, 0, 0);
	float opacity = 1.0f;

	float cornerRadius = 0.0f;
	CornerType cornerType = CornerType::Strict;

	int vShader = 13;
	int pShader = 13;

	bool isDown = false;
	bool isClicked = false;
	bool isReleased = false;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Button,
	active,
	color,
	clickColor,
	opacity,
	cornerRadius,
	cornerType,
	vShader,
	pShader,
	isDown,
	isClicked,
	isReleased)

#endif