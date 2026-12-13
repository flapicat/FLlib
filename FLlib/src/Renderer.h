#pragma once
#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include "Globals.h"

namespace FLlib {									  
	
	struct Vertex
	{
		glm::vec3 Position;
		glm::vec4 Color;
		glm::vec3 Normal = glm::vec3(0.0f);
	};

	struct Transform {
		glm::vec3 Position = glm::vec3(0.0f);
		glm::vec3 Rotation = glm::vec3(0.0f); // Euler angles in degrees (x = pitch, y = yaw, z = roll)
		glm::vec3 Scale    = glm::vec3(1.0f);

		// Translate * Rotate * Scale
		glm::mat4 GetMatrix() const {
			return glm::translate(glm::mat4(1.0f), Position)
				* glm::mat4_cast(glm::quat(glm::radians(Rotation)))
				* glm::scale(glm::mat4(1.0f), Scale);
		}
	};

	struct RectColor {
		glm::vec4 Top    = Color::White;
		glm::vec4 Bottom = Color::White;
		glm::vec4 Left   = Color::White;
		glm::vec4 Right  = Color::White;
		glm::vec4 Back   = Color::White;
		glm::vec4 Front  = Color::White;

		void SetAllSides(const glm::vec4& color) {
			Top    = color;
			Bottom = color;
			Left   = color;
			Right  = color;
			Back   = color;
			Front  = color;
		}
	};

	struct SceneLight {
		glm::vec4 Color = glm::vec4(1.0f);
		float Ambient = 0.1f;
	};

	struct DirectionalLight {
		glm::vec3 Direction = glm::vec3(0.0f,-1.0f,0.0f);
		glm::vec4 Color = glm::vec4(1.0f);
	};

	struct PointLight {
		glm::vec3 Position = glm::vec3(0.1f);
		glm::vec4 Color = glm::vec4(1.0f);
		float Intensity = 1.0f;
		float Range = 10.0f;
	};

	struct Material {
		float Shininess = 0.0f;
		float SpecularStrength = 0.0f;
	};

	class Renderer
	{
	public:
		static void Init();
		static void BeginRender();
		static void EndRender();

		static void RenderLine(const glm::vec3& start, const glm::vec3& end, const glm::vec4& color = Color::White, float thickness = 0.01f);
		static void RenderSphere(const glm::vec3& position, float radius, const glm::vec4& color = Color::White);
		static void RenderSphere(const Transform& transform, const glm::vec4& color = Color::White);
		static void RenderSphere(const glm::mat4& transform, const glm::vec4& color = Color::White);

		static void RenderRect(const glm::vec3& position, const glm::vec3& size, const RectColor& color = RectColor());
		static void RenderRect(const Transform& transform, const RectColor& color = RectColor());
		static void RenderRect(const glm::mat4& transform, const RectColor& color = RectColor()); 

		static void RenderObject(const Vertex* vertices, uint32_t vertexCount, const uint32_t* indices, uint32_t indexCount);
		static void RenderObject(const Vertex* vertices, uint32_t vertexCount, const uint32_t* indices, uint32_t indexCount, const glm::mat4& transform);

		static void SetSceneLight(const SceneLight& light);
		static void AddDirectionalLight(const DirectionalLight& light);
		static void AddPointLight(const PointLight& light);
	private:
		static void ClearLights();
		static Vertex* PushGeometry(uint32_t vertexCount, const uint32_t* indices, uint32_t indexCount);
		static void StartBatch();
		static void NextBatch();
		static void Flush();
	};
}
