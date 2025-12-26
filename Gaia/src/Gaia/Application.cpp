#include "pch.h"
#include "Application.h"
#include "Log.h"
#include "Window/WindowsInput.h"
#include "GaiaCodes.h"
#include"Layer.h"
//#include "Gaia/Renderer/Renderer.h"

//#define GLM_FORCE_DEPTH_ZERO_TO_ONE

#define HZ_BIND_FN(x) std::bind(&Application::x,this,std::placeholders::_1)
/*
std::bind returns a function pointer that can be used as an argument in SetCallBackEvent(), also we are using std::bind
to pass the 'this' pointer as an argument of onEvent while also retriving a function pointer,
with out std::bind it is not possible to call OnEvent with an argument while also retreiving a function pointer
*/

namespace Gaia {

	Application* Application::getApplication;
	uint32_t Application::frameNum = 0;
	TimeStep Application::deltaTime(0.0);

	//this task keeps executing
	struct RunLoopPinnedTask : enki::IPinnedTask
	{
		RunLoopPinnedTask(Application& app)
		{
			ts = &app.taskScheduler;
		}
		void Execute() override
		{
			while (ts->GetIsRunning() && execute)
			{
				ts->WaitForNewPinnedTasks();
				ts->RunPinnedTasks();
			}
		}
		bool execute = true;
		enki::TaskScheduler* ts = nullptr;
	};

	struct AsyncLoadTask : enki::IPinnedTask
	{
		void Execute() override
		{
			while (execute) {
				if (sceneData)
					sceneData->update();
			}
		}

	public:
		bool execute = true;
		std::shared_ptr<AsyncSceneData> sceneData = nullptr;
	};

	Application::Application()
	{
		getApplication = this;
		m_window = ref<Window>(Window::Create({ "Gaia", 1920, 1200 }));
		m_window->SetCallbackEvent(HZ_BIND_FN(OnEvent));

		scene_ = Gaia::Scene::create(SceneDescriptor{
		.meshPath = "",
		.windowWidth = m_window->GetWidth(),
		.windowHeight = m_window->GetHeight()
			});
		//scene_->mesh_->Load("C:/Users/Subhajit/OneDrive/Documents/cornell_box.gltf");
		renderer_ = Gaia::Renderer::create(m_window->GetNativeWindow(), *scene_);
		//renderer_->asyncSceneData->m_MeshPaths.push(strdup("C:/Users/Subhajit/OneDrive/Documents/cornell_box.gltf")); //correct way to add a mesh path 
		//renderer_->asyncSceneData->m_MeshPaths.push(strdup("E:/Bistro_v5_2/bistro_ext.gltf")); //correct way to add a mesh path 
		renderer_->asyncSceneData->m_MeshPaths.push(strdup("C:/Users/Subhajit/OneDrive/Documents/sponza.gltf")); //correct way to add a mesh path 

	}
	//ImGui layer is created when we set the rendering context
	void Application::setImGuiRenderingContext(IContext& context, TextureHandle renderTarget)
	{
		m_ImGuiLayer = new ImGuiLayer(&context);
		m_ImGuiLayer->setRenderTarget(renderTarget);
		PushOverlay(m_ImGuiLayer);
	}

	Application::~Application()
	{
		//m_ImGuiLayer->OnDetach();
	}

	void Application::OnEvent(Event& e)
	{
		EventDispatcher dispach(e);
		dispach.Dispatch<WindowCloseEvent>(HZ_BIND_FN(closeWindow));
		/*dispach.Dispatch<WindowResizeEvent>([](WindowResizeEvent e) {
			Renderer::WindowResize(e.GetWidth(), e.GetHeight());
			return false; });*/
		dispach.Dispatch<KeyPressedEvent>([&](KeyPressedEvent& e) {
			//frameNum = 0;  
			return true; });
		dispach.Dispatch<MouseButtonPressed>([&](MouseButtonPressed& e) {
			//frameNum = 0; 
			return true; });

		GAIA_CORE_TRACE(e);
		for (auto it = m_layerstack.end(); it != m_layerstack.begin();)
		{
			if (e.m_Handeled)
				break;
			(*--it)->OnEvent(e);
		}
	}

	void Application::PushLayer(Layer* layer)
	{
		m_layerstack.PushLayer(layer);
		layer->OnAttach();
	}

	void Application::PushOverlay(Layer* Overlay)
	{
		m_layerstack.PushOverlay(Overlay);
		Overlay->OnAttach();
	}


	bool Application::closeWindow(WindowCloseEvent& EventClose)
	{
		m_Running = false;
		return true;
	}

	void Application::Run()
	{
		GAIA_CORE_INFO("main thread id {}", std::this_thread::get_id());

		enki::TaskSchedulerConfig tsConfig;
		tsConfig.numTaskThreadsToCreate += 1;
		taskScheduler.Initialize(tsConfig);

		//
		RunLoopPinnedTask loopTask(*this);
		loopTask.threadNum = taskScheduler.GetNumTaskThreads() - 1;
		loopTask.m_Priority = enki::TaskPriority::TASK_PRIORITY_LOW;
		taskScheduler.AddPinnedTask(&loopTask);

		/*RunLoopPinnedTask_Texture loopTaskTexture(*this);
		loopTaskTexture.threadNum = taskScheduler.GetNumTaskThreads() - 2;
		loopTaskTexture.m_Priority = enki::TaskPriority::TASK_PRIORITY_LOW;
		taskScheduler.AddPinnedTask(&loopTaskTexture);*/

		AsyncLoadTask asyncTask;
		asyncTask.threadNum = loopTask.threadNum;
		asyncTask.sceneData = renderer_->asyncSceneData;
		asyncTask.m_Priority = enki::TaskPriority::TASK_PRIORITY_LOW;
		taskScheduler.AddPinnedTask(&asyncTask);

		/*AsyncTextureLoadTask asyncTexTask;
		asyncTexTask.threadNum = loopTaskTexture.threadNum;
		asyncTexTask.texData = renderer_->asyncTexData;
		asyncTexTask.m_Priority = enki::TaskPriority::TASK_PRIORITY_LOW;
		taskScheduler.AddPinnedTask(&asyncTexTask);*/

		while (m_Running) //render loop
		{
			m_window->OnUpdate();

			float time = glfwGetTime();
			deltaTime = time - m_LastFrameTime;//this is the delta time (time btn last and present frame or time required to render a frame)
			m_LastFrameTime = time;

			scene_->update(deltaTime);
			renderer_->update(*scene_);
			renderer_->render(*scene_);

			//layers render layer and game layers
			for (Layer* layer : m_layerstack)
				layer->OnUpdate(deltaTime);

			GAIA_ASSERT(m_ImGuiLayer!=nullptr, "Gui layer cannot be null, make sure to set gui layer in the client side")
			//for ImguiLayers
			m_ImGuiLayer->Begin();
			for (Layer* layer : m_layerstack)
				layer->OnImGuiRender();
			m_ImGuiLayer->End();
			frameNum++;
		}
		m_ImGuiLayer->OnDetach();
		asyncTask.execute = false;
		loopTask.execute = false;
		//loopTaskTexture.execute = false;
		//asyncTexTask.execute = false;

		taskScheduler.WaitforAllAndShutdown();
	}


}