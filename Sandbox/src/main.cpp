#include "FLlib.h"
#include "PerspectiveCamera.h"

void ProcessEvents(FLlib::PerspectiveCamera& camera);
void DrawSun(const FLlib::DirectionalLight& light);

int main() {
	FLlib::Log::init();
	auto window = FLlib::Window::Create({1920,1080, "Window"});
	FLlib::Globals::clearColor = glm::vec4(0.0f);
	FLlib::Renderer::Init();
	FLlib::Globals::EnableLighting = true;

	auto& running = FLlib::Globals::AppShouldRun;
	auto& camera = FLlib::Globals::Camera = FLlib::PerspectiveCamera(45.0f, (float)window->GetWidth() / (float)window->GetHeight(), 0.1f, 1000.0f);
	camera.SetPosition({ 0.0f, 6.0f, 16.0f });
	camera.SetRotation(-12.0f, -90.0f);

	// Lights
	FLlib::SceneLight sceneLight;
	sceneLight.Ambient = 0.1f;
	FLlib::Renderer::SetSceneLight(sceneLight);

	FLlib::DirectionalLight sun;
	sun.Direction = { -0.5f, -1.0f, -0.3f };
	sun.Color = { 0.25f, 0.25f, 0.25f, 1.0f };

	FLlib::DirectionalLight secondSun; // orange, shines from the left
	secondSun.Direction = { 1.0f, -0.5f, -0.3f };
	secondSun.Color = { 0.4f, 0.2f, 0.0f, 1.0f };

	FLlib::PointLight pointLights[3];
	pointLights[0].Color = FLlib::Color::Red;
	pointLights[1].Color = FLlib::Color::Lime;
	pointLights[2].Color = FLlib::Color::Blue;
	for (auto& light : pointLights) {
		light.Intensity = 0.8f;
		light.Range = 8.0f;
	}

	// Objects
	FLlib::RectColor floorColor;
	floorColor.SetAllSides({ 0.8f, 0.8f, 0.8f, 1.0f });
	FLlib::RectColor whiteColor;
	FLlib::RectColor orangeColor;
	orangeColor.SetAllSides({ 1.0f, 0.5f, 0.2f, 1.0f });

	// Controls
	bool pointLightsOn = true;
	bool sunOn = true;
	bool secondSunOn = false;
	bool paused = false;
	float angle = 0.0f;

	LOG_INFO("1: point lights, 2: sun, 3: second sun, SPACE: pause, ESC: quit");

	while (running) {
		FLlib::Globals::timeStep.Update();
		ProcessEvents(camera);

		if (FLlib::Input::OnKeyPressed(FLlib::Key::ESCAPE)) running = false;
		if (FLlib::Input::OnKeyPressed(FLlib::Key::NUM_1)) pointLightsOn = !pointLightsOn;
		if (FLlib::Input::OnKeyPressed(FLlib::Key::NUM_2)) sunOn = !sunOn;
		if (FLlib::Input::OnKeyPressed(FLlib::Key::NUM_3)) secondSunOn = !secondSunOn;
		if (FLlib::Input::OnKeyPressed(FLlib::Key::SPACE)) paused = !paused;

		camera.OnUpdate();

		// Move the point lights in a circle around the sphere
		if (!paused)
			angle += FLlib::Globals::timeStep.GetSeconds();
		for (int i = 0; i < 3; i++) {
			const float lightAngle = angle + glm::radians(120.0f * i);
			pointLights[i].Position = { glm::cos(lightAngle) * 2.2f, 1.5f, glm::sin(lightAngle) * 2.2f };
		}

		FLlib::Renderer::BeginRender();

		// Add every light before drawing anything
		if (sunOn) FLlib::Renderer::AddDirectionalLight(sun);
		if (secondSunOn) FLlib::Renderer::AddDirectionalLight(secondSun);
		if (pointLightsOn) {
			for (const auto& light : pointLights)
				FLlib::Renderer::AddPointLight(light);
		}

		FLlib::Renderer::RenderRect({ 0.0f, -0.1f, 0.0f }, { 14.0f, 0.2f, 10.0f }, floorColor);
		FLlib::Renderer::RenderSphere({ 0.0f, 1.0f, 0.0f }, 1.0f, FLlib::Color::White);
		FLlib::Renderer::RenderRect({ -4.0f, 0.75f, 0.0f }, { 1.5f, 1.5f, 1.5f }, whiteColor);
		FLlib::Transform orangeCube;
		orangeCube.Position = { 4.0f, 1.25f, 0.0f };
		orangeCube.Rotation = { angle * 30.0f, angle * 45.0f, 0.0f };
		orangeCube.Scale = { 1.5f, 1.5f, 1.5f };
		FLlib::Renderer::RenderRect(orangeCube, orangeColor);

		// Light markers: lines are unlit, so a short thick one is a small cube that always shows the light's color
		if (pointLightsOn) {
			const glm::vec3 offset = { 0.0f, 0.1f, 0.0f };
			for (const auto& light : pointLights)
				FLlib::Renderer::RenderLine(light.Position - offset, light.Position + offset, light.Color, 0.2f);
		}

		if (sunOn) DrawSun(sun);
		if (secondSunOn) DrawSun(secondSun);

		FLlib::Renderer::EndRender();

		FLlib::Globals::Window->OnUpdate();
	}
}

// Directional lights have no position, so this only shows which way the light travels:
// the marker sits opposite the light direction and the ray points at the sphere
void DrawSun(const FLlib::DirectionalLight& light) {
	const glm::vec3 target = { 0.0f, 1.0f, 0.0f };
	const glm::vec3 position = target - glm::normalize(light.Direction) * 7.0f;

	// Same hue as the light, but at full brightness so dim lights are easy to see
	const glm::vec3 rgb = glm::vec3(light.Color);
	const float brightest = glm::max(rgb.r, glm::max(rgb.g, rgb.b));
	const glm::vec4 color = brightest > 0.0f ? glm::vec4(rgb / brightest, 1.0f) : FLlib::Color::Black;

	const glm::vec3 offset = { 0.0f, 0.3f, 0.0f };
	FLlib::Renderer::RenderLine(position - offset, position + offset, color, 0.6f);
	FLlib::Renderer::RenderLine(position, target, color, 0.03f);
}

void ProcessEvents(FLlib::PerspectiveCamera& camera) {
	while (auto event = FLlib::Events::Poll()) {
		std::visit(FLlib::Overloaded{
			[](const FLlib::WindowResizeEvent& e) { LOG_INFO("Window resized to {}x{}", e.Width, e.Height); },
			[&](const FLlib::MouseScrollEvent& e) { camera.SetFov(glm::clamp(camera.GetFov() - e.YOffset * 2.0f, 10.0f, 90.0f)); },
			[](const auto&) {}
			}, 
			*event
		);
	}
}