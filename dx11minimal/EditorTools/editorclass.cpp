#include "editorclass.h"

using namespace std;


void EditorClass::Initialize()
{
	viewportRect = EditorViewportRect();
	sceneSRV = nullptr;

	editCameraController = Singleton::GetInstance<EditCameraController>();
	dragController = Singleton::GetInstance<DragController>();

	sceneExplorer.Initialize();
}


void EditorClass::Shutdown()
{
	if (editCameraController) {
		editCameraController->Shutdown();
		delete editCameraController;
		editCameraController = 0;
	}

	if (dragController) {
		dragController->Shutdown();
		delete dragController;
		dragController = 0;
	}
}


void EditorClass::Update()
{
	ImGui_ImplDX11_NewFrame();
	ImGui_ImplWin32_NewFrame();
	ImGui::NewFrame();

	ImGuiViewport* mainViewport = ImGui::GetMainViewport();
	// Убрали ImGuiDockNodeFlags_PassthruCentralNode, так как сцену рисуем внутри окна Viewport
	ImGuiID dockspaceId = ImGui::DockSpaceOverViewport(0, mainViewport);

	static bool firstTime = true;
	if (firstTime)
	{
		firstTime = false;
		// Принудительно собираем стартовый макет, если он еще не был разбит
		if (ImGui::DockBuilderGetNode(dockspaceId) == nullptr || !ImGui::DockBuilderGetNode(dockspaceId)->IsSplitNode())
		{
			ImGui::DockBuilderRemoveNode(dockspaceId);
			ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
			ImGui::DockBuilderSetNodeSize(dockspaceId, mainViewport->Size);

			ImGuiID dockMainId = dockspaceId;
			ImGuiID dockRightId = ImGui::DockBuilderSplitNode(dockMainId, ImGuiDir_Right, 0.22f, nullptr, &dockMainId);

			ImGui::DockBuilderDockWindow("Scene Explorer", dockRightId);
			ImGui::DockBuilderDockWindow("Viewport", dockMainId);
			ImGui::DockBuilderFinish(dockspaceId);
		}
	}

	editCameraController->Update();
	dragController->Update();

	sceneExplorer.Update();
	SetViewport();

	ImGui::Render();
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}



void EditorClass::SetViewport()
{
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	ImGui::Begin("Viewport");

	ImVec2 viewportMinRegion = ImGui::GetWindowContentRegionMin();
	ImVec2 windowPos = ImGui::GetWindowPos();
	viewportRect.x = windowPos.x + viewportMinRegion.x;
	viewportRect.y = windowPos.y + viewportMinRegion.y;

	ImVec2 viewportPanelSize = ImGui::GetContentRegionAvail();
	viewportRect.width = max(1.0f, viewportPanelSize.x);
	viewportRect.height = max(1.0f, viewportPanelSize.y);

	if (sceneSRV)
	{
		ImGui::Image((ImTextureID)sceneSRV, viewportPanelSize);
	}

	ImGui::End();
	ImGui::PopStyleVar();
}
