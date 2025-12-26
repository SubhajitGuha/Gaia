#include "pch.h"
#include "Scene.h"
#include "Gaia/Renderer/Vulkan/VulkanClasses.h"
#include "Gaia/Application.h"

namespace Gaia {
	Scene::Scene(const SceneDescriptor& desc) : sceneDesc_(desc)
	{
		mainCamera_ = std::make_unique<EditorCamera>(desc.windowWidth, desc.windowHeight);
		mesh_ = std::make_unique<LoadMesh>(desc.meshPath);
	}
	Scene::~Scene()
	{
	}
	std::shared_ptr<Scene> Scene::create(const SceneDescriptor& desc)
	{
		return std::make_shared<Scene>(desc);
	}
	void Scene::Load()
	{

	}

	glm::mat4 Scene::getLocalTransform(int nodeHierarchyIndex)
	{
		return mesh_->m_transforms[nodeHierarchyIndex].localTransform;
	}

	void Scene::setTransform(int nodeHierarchyIndex, glm::mat4& newTransform)
	{
		isTransformUpdated_ = true;
		mesh_->m_transforms[nodeHierarchyIndex].localTransform = newTransform;
		updateTransform(nodeHierarchyIndex);
	}

	glm::mat4 Scene::getGlobalTransform(int nodeHierarchyIndex)
	{
		return mesh_->m_transforms[nodeHierarchyIndex].globalTransform;
	}

	void Scene::updateTransform(int nodeIndex)
	{
		if (nodeIndex == -1)
		{
			return;
		}
		Transform& current_transform = mesh_->m_transforms[nodeIndex];
		if (current_transform.parent != -1)
			current_transform.globalTransform = mesh_->m_transforms[current_transform.parent].globalTransform * current_transform.localTransform;
		else
			current_transform.globalTransform = current_transform.localTransform;

		updateTransform(current_transform.firstChild);
		updateTransform(current_transform.nextSibling);
	}

	void Scene::update(TimeStep ts)
	{
		mainCamera_->OnUpdate(ts);
	}
	void Scene::onEvent(Event& event)
	{
		mainCamera_->OnEvent(event);
	}
}