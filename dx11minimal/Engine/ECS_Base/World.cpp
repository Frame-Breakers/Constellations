////////////////////////////////////////////////////////////////////////////////
// Filename: World.cpp
////////////////////////////////////////////////////////////////////////////////
#include "world.h"
#include "../Lib/singleton.h"

using namespace std;


World::World()
{
}


World::World(const World& other)
{
}


World::~World()
{
}


void World::Initialize()
{
	m_Camera = Singleton::GetInstance<CameraClass>();
	m_Camera->position = point3d(0.0f, 0.0f, -10.0f);

	entityStorage = Singleton::GetInstance<EntityStorage>();
#ifdef _EDITOR
	editor = Singleton::GetInstance<EditorClass>();
#endif
}


void World::Shutdown()
{
	size_t size = computeSystems.size();
	for (int i = 0; i < size; i++)
	{
		computeSystems[i]->Shutdown();
	}

	size = physicSystems.size();
	for (int i = 0; i < size; i++)
	{
		physicSystems[i]->Shutdown();
	}

	size = renderSystems.size();
	for (int i = 0; i < size; i++)
	{
		renderSystems[i]->Shutdown();
	}

	if (entityStorage) {
		entityStorage->Shutdown();
		entityStorage = 0;
	}
}


void World::PreCalculations()
{
	InputAssembler::IA(InputAssembler::topology::triList);
	Blend::Blending(Blend::blendmode::alpha, Blend::blendop::add);
	Depth::Depth(Depth::depthmode::off);
	Rasterizer::Cull(Rasterizer::cullmode::off);

	RenderPerlinNoise();
	RenderVoronoiNoise();
	RenderStarNoise();

	Textures::RenderTarget(1, 0);
}


void World::UpdateCompute()
{
	size_t size = computeSystems.size();
	for (int i = 0; i < size; i++)
	{
		computeSystems[i]->Update(*entityStorage, timer::deltaTimeS);
	}
}


void World::UpdatePhysic()
{
	size_t size = physicSystems.size();
	for (int i = 0; i < size; i++)
	{
		physicSystems[i]->Update(*entityStorage, timer::deltaTimeS);
	}
}


void World::UpdateAudio()
{
	size_t size = audioSystems.size();
	for (int i = 0; i < size; i++)
	{
		audioSystems[i]->Update(*entityStorage, timer::deltaTimeS);
	}
}


void World::UpdateRender()
{
	// Updating time in const buffer
	ConstBuf::frame.time = XMFLOAT4{ (float)timer::frameBeginTime * 0.01f, 0, 0, 0 };
	ConstBuf::UpdateFrame();
	ConstBuf::ConstToVertex(4);
	ConstBuf::ConstToGeometry(4);
	ConstBuf::ConstToPixel(4);

	if (firstFrame) {
		firstFrame = false;
		PreCalculations();
	}
	NoisesToShaders();

	Textures::RenderTarget(1, 0);
	// Clear the buffers to begin the scene.
	Draw::Clear({ 0.0f, 0.0588f, 0.1176f, 1.0f });
	Draw::ClearDepth();

	InputAssembler::IA(InputAssembler::topology::triList);
	Blend::Blending(Blend::blendmode::alpha, Blend::blendop::add);
	Depth::Depth(Depth::depthmode::off);
	Rasterizer::Cull(Rasterizer::cullmode::off);

	m_Camera->Render();

	size_t size = renderSystems.size();
	for (int i = 0; i < size; i++)
	{
		renderSystems[i]->Update(*entityStorage, timer::deltaTimeS);
	}

	//Textures::CreateMipMap();
	Draw::OutputRenderTextures();

	Blend::Blending(Blend::blendmode::off, Blend::blendop::add);
	Depth::Depth(Depth::depthmode::off);
	Rasterizer::Cull(Rasterizer::cullmode::off);

#ifdef _EDITOR
	D3D11_VIEWPORT sceneViewport = {};
	sceneViewport.TopLeftX = editor->viewportRect.x;
	sceneViewport.TopLeftY = editor->viewportRect.y;
	sceneViewport.Width = editor->viewportRect.width;
	sceneViewport.Height = editor->viewportRect.height;
	sceneViewport.MinDepth = 0.0f;
	sceneViewport.MaxDepth = 1.0f;
	context->RSSetViewports(1, &sceneViewport);
#endif

	Shaders::vShader(10);
	Shaders::pShader(100);
	context->Draw(6, 0);

#ifdef _EDITOR
	WindowClass* win = Singleton::GetInstance<WindowClass>();
	D3D11_VIEWPORT fullViewport = {};
	fullViewport.TopLeftX = 0.0f;
	fullViewport.TopLeftY = 0.0f;
	fullViewport.Width = float(win->width);
	fullViewport.Height = float(win->height);
	fullViewport.MinDepth = 0.0f;
	fullViewport.MaxDepth = 1.0f;
	context->RSSetViewports(1, &fullViewport);
#endif
}

///////////////////////
// PRIVATE FUNCTIONS //
///////////////////////

void World::RenderPerlinNoise() {
	Textures::RenderTarget("PerlinNoise", 0);
	Shaders::vShader(10);
	Shaders::pShader(200);
	Draw::Clear({ 0.0f, 0.0f, 0.0f, 1.0f });
	context->Draw(6, 0);
	Textures::CreateMipMap();
}

void World::RenderVoronoiNoise() {
	Textures::RenderTarget("VoronoiNoise", 0);
	Shaders::pShader(201);
	Draw::Clear({ 0.0f, 0.0f, 0.0f, 1.0f });
	context->Draw(6, 0);
	Textures::CreateMipMap();
}

void World::RenderStarNoise() {
	Textures::RenderTarget("StarNoise", 0);
	Shaders::vShader(10);
	Shaders::pShader(202);
	Draw::Clear({ 0.0f, 0.0f, 0.0f, 1.0f });
	context->Draw(6, 0);
	Textures::CreateMipMap();
}

void World::NoisesToShaders() {
	Textures::TextureToShader("PerlinNoise", 1);
	Textures::TextureToShader("VoronoiNoise", 2);
	Textures::TextureToShader("StarNoise", 3);
}