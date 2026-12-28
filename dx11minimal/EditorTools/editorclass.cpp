#include "editorclass.h"
#include "UI/enumRegister.h"
#include "UI/assetRegister.h"

using namespace std;


void EditorClass::Initialize()
{
	viewportRect = EditorViewportRect();
	sceneSRV = nullptr;

	undoManager = Singleton::GetInstance<UndoManager>();

	editCameraController = Singleton::GetInstance<EditCameraController>();
	dragController = Singleton::GetInstance<DragController>();

	enumRegister::InitEnumRegister();
	assetRegister::InitAssetRegister();

	sceneExplorer.Initialize();
	inspector.Initialize();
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
	ImGuizmo::BeginFrame();

	ImGuiViewport* mainViewport = ImGui::GetMainViewport();
	// PassthruCentralNode делает центральную часть прозрачной и не перехватывает клики мыши
	ImGuiID dockspaceId = ImGui::DockSpaceOverViewport(0, mainViewport, ImGuiDockNodeFlags_PassthruCentralNode);

	static bool firstTime = true;
	if (firstTime)
	{
		firstTime = false;
		if (ImGui::DockBuilderGetNode(dockspaceId) == nullptr || !ImGui::DockBuilderGetNode(dockspaceId)->IsSplitNode())
		{
			ImGui::DockBuilderRemoveNode(dockspaceId);
			ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace | ImGuiDockNodeFlags_PassthruCentralNode);
			ImGui::DockBuilderSetNodeSize(dockspaceId, mainViewport->Size);

			ImGuiID dockMainId = dockspaceId;
			// Отрезаем правую колонку (22% ширины экрана)
			ImGuiID dockRightId = ImGui::DockBuilderSplitNode(dockMainId, ImGuiDir_Right, 0.22f, nullptr, &dockMainId);
			// Делим правую колонку пополам по вертикали: верх (50%) — Scene Explorer, низ (50%) — Inspector
			ImGuiID dockRightBottomId = ImGui::DockBuilderSplitNode(dockRightId, ImGuiDir_Down, 0.50f, nullptr, &dockRightId);

			// Пристыковываем только боковые панели (Viewport не создаем!)
			ImGui::DockBuilderDockWindow("Scene Explorer", dockRightId);
			ImGui::DockBuilderDockWindow("Inspector", dockRightBottomId);
			ImGui::DockBuilderFinish(dockspaceId);
		}
	}

	// Автоматический расчет прямоугольника сцены между ВСЕМИ панелями (справа, слева, сверху, снизу)
	if (ImGuiDockNode* centralNode = ImGui::DockBuilderGetCentralNode(dockspaceId))
	{
		viewportRect.x = centralNode->Pos.x - mainViewport->Pos.x;
		viewportRect.y = centralNode->Pos.y - mainViewport->Pos.y;
		viewportRect.width = max(1.0f, centralNode->Size.x);
		viewportRect.height = max(1.0f, centralNode->Size.y);
	}

	// Блокируем управление камерой, ТОЛЬКО если курсор наведен на панель ImGui
	if (!ImGui::GetIO().WantCaptureMouse && !ImGuizmo::IsUsing())
	{
		editCameraController->Update();
	}
	dragController->Update(viewportRect);

	undoManager->UpdateHotkeys();

	sceneExplorer.Update();
	inspector.Update();

	ImGui::Render();
	ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}
