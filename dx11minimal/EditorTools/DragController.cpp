#include "DragController.h"

#include "../Engine/Lib/input.h"
#include "../Engine/Lib/timer.h"
#include "../Engine/Lib/logging.h"

#include "../Engine/Utils/componentutils.h"

#include "../GlobalConfigs.h"

#include <DirectXMath.h>

using namespace std;
using namespace DirectX;


void DragController::Initialize()
{
	camera = Singleton::GetInstance<CameraClass>();
	mouse = Singleton::GetInstance<MouseClass>();
	collisionManager = Singleton::GetInstance<CollisionManagerClass>();
	entityStorage = Singleton::GetInstance<EntityStorage>();
    undoManager = Singleton::GetInstance<UndoManager>();
}


void DragController::Shutdown()
{
	if (camera)
		camera = 0;

	if (mouse)
		mouse = 0;

	if (collisionManager)
		collisionManager = 0;

	if (entityStorage)
		entityStorage = 0;
}


void DragController::Update(const EditorViewportRect& viewportRect)
{
	ProcessHotkeys();
	DrawGizmo(viewportRect);       // 1. Сначала обрабатываем стрелки/кольца гизмо
	ProcessSelectionAndPivotDrag(); // 2. Если по стрелкам не попали — выделяем объект или тащим за пивот
	ProcessSave();
}


void DragController::ProcessHotkeys()
{
    // Не переключаем режимы, если печатаем текст в Inspector или зажата ПКМ (полёт камеры)
    if (ImGui::GetIO().WantTextInput || mouse->IsRButtonDown())
        return;

    if (ImGui::IsKeyPressed(ImGuiKey_1)) gizmoOperation = ImGuizmo::TRANSLATE; // только стрелки
    if (ImGui::IsKeyPressed(ImGuiKey_2)) gizmoOperation = ImGuizmo::ROTATE;    // только вращение
    if (ImGui::IsKeyPressed(ImGuiKey_3)) gizmoOperation = ImGuizmo::SCALE;     // только масштаб
    if (ImGui::IsKeyPressed(ImGuiKey_4)) gizmoOperation = ImGuizmo::UNIVERSAL; // всё вместе!

    if (ImGui::IsKeyPressed(ImGuiKey_X))
        gizmoMode = (gizmoMode == ImGuizmo::WORLD) ? ImGuizmo::LOCAL : ImGuizmo::WORLD;
}

void DragController::DrawGizmo(const EditorViewportRect& viewportRect)
{
    if (!selectedEntity || selectedEntity->IsDeleting())
        return;

    Transform* tr = selectedEntity->GetComponent<Transform>();
    if (!tr)
        return;

    Transform wtr = GetWorldTransform(selectedEntity);

    // Настраиваем область рисования гизмо строго по вашему центральному вьюпорту!
    ImGuizmo::SetOrthographic(false);
    ImGuizmo::SetDrawlist(ImGui::GetBackgroundDrawList()); // рисуем на фоне (под окнами ImGui)
    ImGuizmo::SetRect(
        viewportRect.x,
        viewportRect.y,
        viewportRect.width,
        viewportRect.height
    );

    // 1. Получаем матрицы View и Projection вашей камеры (проверьте имена полей в CameraClass!)
    XMFLOAT4X4 viewMat, projMat;
    XMStoreFloat4x4(&viewMat, camera->GetViewMatrix());       // или camera->mView
    XMStoreFloat4x4(&projMat, camera->GetProjectionMatrix()); // или camera->mProjection

    // 2. Собираем мировую матрицу объекта из Scale * Rotation * Translation
    XMMATRIX mScale = XMMatrixScaling(wtr.scale.x, wtr.scale.y, wtr.scale.z);
    XMMATRIX mTrans = XMMatrixTranslation(wtr.position.x, wtr.position.y, wtr.position.z);
    XMMATRIX worldMat = mScale * wtr.mRotation * mTrans;

    // Если объект дочерний — учитываем матрицу родителя (если у вас есть утилита мирового Transform, используйте её)
    XMFLOAT4X4 modelMat;
    XMStoreFloat4x4(&modelMat, worldMat);

    // Отслеживаем начало и конец перетаскивания стрелок гизмо
    static bool wasUsingGizmo = false;
    bool isUsingNow = ImGuizmo::IsUsing();

    if (isUsingNow && !wasUsingGizmo)
        undoManager->BeginContinuousEdit();
    else if (!isUsingNow && wasUsingGizmo)
        undoManager->EndContinuousEdit();

    wasUsingGizmo = isUsingNow;

    // 3. Отрисовка и интерактив гизмо
    if (ImGuizmo::Manipulate(
        (float*)&viewMat,
        (float*)&projMat,
        gizmoOperation,
        gizmoMode,
        (float*)&modelMat))
    {
        XMMATRIX newWorldMat = XMLoadFloat4x4(&modelMat);
        XMMATRIX newLocalMat = newWorldMat;

        // Если у объекта есть родитель с Transform — переводим из мировых координат в локальные
        Entity* parentEntity = selectedEntity->GetParent();
        if (parentEntity)
        {
            Transform parentWtr = GetWorldTransform(parentEntity);
            XMMATRIX pScale = XMMatrixScaling(parentWtr.scale.x, parentWtr.scale.y, parentWtr.scale.z);
            XMMATRIX pTrans = XMMatrixTranslation(parentWtr.position.x, parentWtr.position.y, parentWtr.position.z);
            XMMATRIX parentWorldMat = pScale * parentWtr.mRotation * pTrans;

            XMVECTOR det;
            XMMATRIX invParentWorldMat = XMMatrixInverse(&det, parentWorldMat);
            newLocalMat = newWorldMat * invParentWorldMat;
        }

        XMFLOAT4X4 localModelMat;
        XMStoreFloat4x4(&localModelMat, newLocalMat);

        // Разбираем локальную матрицу обратно в локальные position, rotation и scale
        float matrixTranslation[3], matrixRotation[3], matrixScale[3];
        ImGuizmo::DecomposeMatrixToComponents((float*)&localModelMat, matrixTranslation, matrixRotation, matrixScale);

        tr->position = point3d(matrixTranslation[0], matrixTranslation[1], matrixTranslation[2]);
        tr->scale = point3d(matrixScale[0], matrixScale[1], matrixScale[2]);

        tr->mRotation = XMMatrixRotationRollPitchYaw(
            XMConvertToRadians(matrixRotation[0]),
            XMConvertToRadians(matrixRotation[1]),
            XMConvertToRadians(matrixRotation[2])
        );
    }
}

void DragController::ProcessSelectionAndPivotDrag()
{
    if ((mouse->IsLButtonClicked() || mouse->IsLButtonReleased()) &&
        (ImGui::GetIO().WantCaptureMouse || ImGuizmo::IsOver() || ImGuizmo::IsUsing()))
    {
        if (dragEntity != nullptr)
        {
            undoManager->EndContinuousEdit();
        }
        dragEntity = nullptr;
        dragTransform = nullptr;
        return;
    }

    if (mouse->IsLButtonClicked())
    {
        point3d mouseDirection = mouse->GetMouseDirection();
        RayInfo rayInfo = RayInfo(camera->position, mouseDirection * SELECT_DISTANCE, CollisionFilter::Group::_editorSelect, false);
        RaycastResult result = collisionManager->Raycast(rayInfo);

        if (!result.hit || result.entity == nullptr)
        {
            // Клик в пустоту на сцене — снимаем выделение
            selectedEntity = nullptr;
            return;
        }

        pair<Entity*, Transform*> ancestor = result.entity->GetUpperAncestorWithComponent<Transform>();
        if (!ancestor.first || !ancestor.second)
            return;

        // Выделяем объект в редакторе (подсветится и в Scene Explorer, и в Inspector)
        selectedEntity = ancestor.first;

        if (allowPivotDrag)
        {
            dragEntity = ancestor.first;
            dragTransform = ancestor.second;
            dragDistance = (result.position - camera->position).magnitude();
            dragOffset = dragTransform->position - result.position;

            undoManager->BeginContinuousEdit();
        }
    }
    else if (mouse->IsLButtonReleased())
    {
        if (dragEntity != nullptr)
        {
            undoManager->EndContinuousEdit();
        }
        dragEntity = nullptr;
        dragTransform = nullptr;
    }

    DragByPivot();
}


void DragController::DragByPivot()
{
	if (!dragEntity || !dragTransform)
		return;

	point3d mousePos = camera->position + mouse->GetMouseDirection() * dragDistance + dragOffset;
	dragTransform->position = mousePos;
}


void DragController::ProcessSave()
{
	if (input::IsKeyDown(VK_LCONTROL) && input::IsKeyDown(VK_LSHIFT) && input::IsKeyPressed('S')) {
		for (Entity* entity : entityStorage->gameScene->GetChildren()) {
			entityStorage->SaveEntityToFile(entity, entity->name);
		}
	}
}