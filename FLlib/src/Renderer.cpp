#include "Renderer.h"
#include <memory>
#include <cstring>
#include <cmath>

#include <glm/gtc/constants.hpp>

#include <glad/glad.h>

#include "VertexArray.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
#include "Log.h"
#include "Globals.h"

namespace FLlib {
	static const char* VertexShader = R"(
		#version 460 core
		layout(location = 0) in vec3 a_Position;
		layout(location = 1) in vec4 a_Color;
		layout(location = 2) in vec3 a_Normal;

		uniform mat4 u_ViewProjection;

		out vec4 v_Color;
		out vec3 v_Normal;
		out vec3 v_WorldPosition;

		void main()
		{
			v_Color = a_Color;
			v_Normal = a_Normal;
			v_WorldPosition = a_Position;
			gl_Position = u_ViewProjection * vec4(a_Position, 1.0);
		}
	)";

	static const char* FragmentShader = R"(
		#version 460 core
		in vec4 v_Color;
		in vec3 v_Normal;
		in vec3 v_WorldPosition;

		out vec4 o_Color;
		
		struct SceneLight {
			vec4 Color;
			float Ambient;
		};

		struct DirectionalLight {
			vec3 Direction;
			vec4 Color;
		};

		struct PointLight {
			vec3 Position;
			vec4 Color;
			float Intensity;
			float Range;
		};

		uniform SceneLight u_SceneLight;

		uniform DirectionalLight u_DirectionalLights[4];
		uniform int u_DirectionalLightCount;

		uniform PointLight u_PointLights[16];
		uniform int u_PointLightCount;

		vec3 CalculateDirLight(DirectionalLight light, vec3 normalizedNormal){
			vec3 lightDir = normalize(-light.Direction);

			float diffuse = max(dot(normalizedNormal, lightDir), 0.0);

			return diffuse * light.Color.rgb;
		}

		vec3 CalculatePosLight(PointLight light, vec3 normalizedNormal){
			vec3 vector = light.Position - v_WorldPosition;
			float distance = length(vector);
			if (distance < 0.001 || distance >= light.Range)
				return vec3(0.0);
			vec3 direction = vector / distance;
			float diffuse = max(dot(normalizedNormal, direction),0.0);

			float ratio = distance / light.Range;
			float falloff = clamp(1.0 - ratio * ratio, 0.0, 1.0);
			float attenuation = falloff * falloff;

			vec3 Light = light.Color.rgb*light.Intensity*diffuse*attenuation;
			return Light;
		}

		void main()
		{
			if (dot(v_Normal, v_Normal) < 0.000001) {
			    o_Color = v_Color;
			    return;
			}
			vec3 nNormal = normalize(v_Normal);
			vec3 total_light = u_SceneLight.Color.rgb * u_SceneLight.Ambient;
			
			for(int i = 0 ; i < u_DirectionalLightCount ; i++){
				vec3 DirLight = CalculateDirLight(u_DirectionalLights[i],nNormal);
				total_light += DirLight;
			}
			for(int i = 0 ; i < u_PointLightCount ; i++){
				vec3 PosLight = CalculatePosLight(u_PointLights[i],nNormal);
				total_light += PosLight;
			}

			o_Color = vec4(v_Color.rgb * total_light, v_Color.a);
		}
	)";

	static_assert(sizeof(Vertex) == sizeof(float) * (3 + 4 + 3), "Vertex must match the buffer layout");

	struct RendererData
	{
		static constexpr uint32_t MaxVertices = 100000;
		static constexpr uint32_t MaxIndices = 100000;

		std::shared_ptr<VertexArray> VertexArray;
		std::shared_ptr<VertexBuffer> VertexBuffer;
		std::shared_ptr<IndexBuffer> IndexBuffer;
		std::shared_ptr<Shader> Shader;

		Vertex Vertices[MaxVertices];
		uint32_t Indices[MaxIndices];
		uint32_t VertexCount = 0;
		uint32_t IndexCount = 0;

		glm::mat4 ViewProjection = glm::mat4(1.0f);

		SceneLight SceneLight;
		static constexpr uint32_t MaxDirectionalLights = 4;
		std::array<DirectionalLight, MaxDirectionalLights> DirectionalLights;
		uint32_t DirLightCount = 0;
		static constexpr uint32_t MaxPointLights = 16;
		std::array<PointLight, MaxPointLights> PointLights;
		uint32_t PointLightsCount = 0;
	};
	static std::unique_ptr<RendererData> s_Data;

	void Renderer::Init() {
		s_Data = std::make_unique<RendererData>();

		glEnable(GL_DEPTH_TEST);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		s_Data->VertexArray = VertexArray::Create();

		s_Data->VertexBuffer = VertexBuffer::Create(RendererData::MaxVertices * sizeof(Vertex));
		s_Data->VertexBuffer->SetLayout({
			{ ShaderDataType::Float3, "a_Position" },
			{ ShaderDataType::Float4, "a_Color" },
			{ ShaderDataType::Float3, "a_Normal" }
			});
		s_Data->VertexArray->SetVertexBuffer(s_Data->VertexBuffer);

		s_Data->IndexBuffer = IndexBuffer::Create(RendererData::MaxIndices);
		s_Data->VertexArray->SetIndexBuffer(s_Data->IndexBuffer);

		s_Data->Shader = Shader::Create(VertexShader, FragmentShader);
	}

	void Renderer::BeginRender() {
		s_Data->ViewProjection = Globals::Camera.GetViewProjection();
		ClearLights();
		StartBatch();
	}

	void Renderer::EndRender() {
		Flush();
	}

	void Renderer::RenderLine(const glm::vec3& start, const glm::vec3& end, const glm::vec4& color, float thickness)
	{
		const glm::vec3 delta = end - start;
		const float length = glm::length(delta);
		if (length <= 0.0f || thickness <= 0.0f)
			return;

		const glm::vec3 dir = delta / length;
		const glm::vec3 helper = std::abs(dir.y) < 0.99f ? glm::vec3(0.0f, 1.0f, 0.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
		const glm::vec3 a = glm::normalize(glm::cross(helper, dir)) * (thickness * 0.5f);
		const glm::vec3 b = glm::normalize(glm::cross(dir, a)) * (thickness * 0.5f);

		Vertex vertices[] = {
			{start - a - b, color},
			{start + a - b, color},
			{start + a + b, color},
			{start - a + b, color},

			{end - a - b, color},
			{end + a - b, color},
			{end + a + b, color},
			{end - a + b, color}
		};

		uint32_t indices[] = {
			// Start
			0, 2, 1, 0, 3, 2,
			// End
			4, 5, 6, 4, 6, 7,
			// Sides
			0, 1, 5, 0, 5, 4,
			1, 2, 6, 1, 6, 5,
			2, 3, 7, 2, 7, 6,
			3, 0, 4, 3, 4, 7
		};

		RenderObject(vertices, 8, indices, 36);
	}

	void Renderer::RenderSphere(const glm::vec3& position, float radius, const glm::vec4& color)
	{
		constexpr uint32_t Stacks = 16;   // rings from top to bottom
		constexpr uint32_t Sectors = 32;  // slices around the Y axis
		constexpr uint32_t VertexCount = (Stacks + 1) * (Sectors + 1);
		constexpr uint32_t IndexCount = Sectors * (Stacks - 1) * 6;

		Vertex vertices[VertexCount];
		uint32_t indices[IndexCount];

		const float pi = glm::pi<float>();

		uint32_t v = 0;
		for (uint32_t i = 0; i <= Stacks; i++)
		{
			const float phi = pi * 0.5f - pi * (float)i / Stacks;  // +90 deg (top) to -90 deg (bottom)
			const float ringRadius = cos(phi);  // on the unit sphere
			const float y = sin(phi);

			for (uint32_t j = 0; j <= Sectors; j++)
			{
				const float theta = 2.0f * pi * (float)j / Sectors;
				const glm::vec3 normal = { ringRadius * cos(theta), y, -ringRadius * sin(theta) };
				vertices[v++] = { position + normal * radius, color, normal };
			}
		}

		uint32_t n = 0;
		for (uint32_t i = 0; i < Stacks; i++)
		{
			uint32_t k1 = i * (Sectors + 1);  // current ring
			uint32_t k2 = k1 + Sectors + 1;   // next ring

			for (uint32_t j = 0; j < Sectors; j++, k1++, k2++)
			{
				if (i != 0)
				{
					indices[n++] = k1;
					indices[n++] = k2;
					indices[n++] = k1 + 1;
				}
				if (i != Stacks - 1)
				{
					indices[n++] = k1 + 1;
					indices[n++] = k2;
					indices[n++] = k2 + 1;
				}
			}
		}

		RenderObject(vertices, VertexCount, indices, IndexCount);
	}
	
	void Renderer::RenderRect(const glm::vec3& position, const glm::vec3& size, const RectColor& color) {

		Vertex vertices[] = {
			// Back
			{{-0.5f, -0.5f, -0.5f}, color.Back, {0.0f, 0.0f, -1.0f}},
			{{ 0.5f, -0.5f, -0.5f}, color.Back, {0.0f, 0.0f, -1.0f}},
			{{ 0.5f,  0.5f, -0.5f}, color.Back, {0.0f, 0.0f, -1.0f}},
			{{-0.5f,  0.5f, -0.5f}, color.Back, {0.0f, 0.0f, -1.0f}},

			// Front
			{{-0.5f, -0.5f,  0.5f}, color.Front, {0.0f, 0.0f, 1.0f}},
			{{ 0.5f, -0.5f,  0.5f}, color.Front, {0.0f, 0.0f, 1.0f}},
			{{ 0.5f,  0.5f,  0.5f}, color.Front, {0.0f, 0.0f, 1.0f}},
			{{-0.5f,  0.5f,  0.5f}, color.Front, {0.0f, 0.0f, 1.0f}},

			// Left
			{{-0.5f, -0.5f, -0.5f}, color.Left, {-1.0f, 0.0f, 0.0f}},
			{{-0.5f,  0.5f, -0.5f}, color.Left, {-1.0f, 0.0f, 0.0f}},
			{{-0.5f,  0.5f,  0.5f}, color.Left, {-1.0f, 0.0f, 0.0f}},
			{{-0.5f, -0.5f,  0.5f}, color.Left, {-1.0f, 0.0f, 0.0f}},

			// Right
			{{ 0.5f, -0.5f, -0.5f}, color.Right, {1.0f, 0.0f, 0.0f}},
			{{ 0.5f,  0.5f, -0.5f}, color.Right, {1.0f, 0.0f, 0.0f}},
			{{ 0.5f,  0.5f,  0.5f}, color.Right, {1.0f, 0.0f, 0.0f}},
			{{ 0.5f, -0.5f,  0.5f}, color.Right, {1.0f, 0.0f, 0.0f}},

			// Bottom
			{{-0.5f, -0.5f, -0.5f}, color.Bottom, {0.0f, -1.0f, 0.0f}},
			{{ 0.5f, -0.5f, -0.5f}, color.Bottom, {0.0f, -1.0f, 0.0f}},
			{{ 0.5f, -0.5f,  0.5f}, color.Bottom, {0.0f, -1.0f, 0.0f}},
			{{-0.5f, -0.5f,  0.5f}, color.Bottom, {0.0f, -1.0f, 0.0f}},

			// Top
			{{-0.5f,  0.5f, -0.5f}, color.Top, {0.0f, 1.0f, 0.0f}},
			{{ 0.5f,  0.5f, -0.5f}, color.Top, {0.0f, 1.0f, 0.0f}},
			{{ 0.5f,  0.5f,  0.5f}, color.Top, {0.0f, 1.0f, 0.0f}},
			{{-0.5f,  0.5f,  0.5f}, color.Top, {0.0f, 1.0f, 0.0f}}
		};

		uint32_t indices[] = {
			// Back
			0, 1, 2, 2, 3, 0,
			// Front
			4, 6, 5, 6, 4, 7,
			// Left
			8, 9, 10, 10, 11, 8,
			// Right
			12, 14, 13, 14, 12, 15,
			// Bottom
			16, 17, 18, 18, 19, 16,
			// Top
			20, 22, 21, 22, 20, 23
		};

		// Scale the unit cube to `size` and move it to `position` (its center)
		for (Vertex& vertex : vertices)
			vertex.Position = position + vertex.Position * size;

		RenderObject(vertices, 24, indices, 36);
	}

	void Renderer::RenderObject(const Vertex* vertices, uint32_t vertexCount, const uint32_t* indices, uint32_t indexCount)
	{
		if (vertexCount > RendererData::MaxVertices || indexCount > RendererData::MaxIndices)
		{
			LOG_ERROR("Renderer::PushObject: object too large for a batch ({} vertices, {} indices)", vertexCount, indexCount);
			return;
		}

		if (s_Data->VertexCount + vertexCount > RendererData::MaxVertices ||
			s_Data->IndexCount + indexCount > RendererData::MaxIndices)
			NextBatch();

		const uint32_t baseVertex = s_Data->VertexCount;

		std::memcpy(&s_Data->Vertices[baseVertex], vertices, vertexCount * sizeof(Vertex));

		for (uint32_t i = 0; i < indexCount; i++)
			s_Data->Indices[s_Data->IndexCount + i] = baseVertex + indices[i];

		s_Data->VertexCount += vertexCount;
		s_Data->IndexCount += indexCount;
	}

	void Renderer::SetSceneLight(const SceneLight& light)
	{
		s_Data->SceneLight = light;
	}

	void Renderer::AddDirectionalLight(const DirectionalLight& light)
	{
		if (s_Data->DirLightCount == s_Data->MaxDirectionalLights) {
			LOG_WARN("Directional light list is full - light will be ignored");
			return;
		}
		if (light.Direction == glm::vec3(0.0f)) {
			LOG_WARN("invalid Direction, Direction == 0.0f - light will be ignored");
			return;
		}
		s_Data->DirectionalLights.at(s_Data->DirLightCount) = light;
		s_Data->DirLightCount++;
	}

	void Renderer::AddPointLight(const PointLight& light)
	{
		if (s_Data->PointLightsCount == s_Data->MaxPointLights) {
			LOG_WARN("Point light list is full - light will be ignored");
			return;
		}
		if (light.Range <= 0.0f) {
			LOG_WARN("Invalid Range, Range <= 0.0f - light will be ignored");
			return;
		}
		s_Data->PointLights.at(s_Data->PointLightsCount) = light;
		s_Data->PointLightsCount++;
	}

	void Renderer::ClearLights()
	{
		s_Data->DirLightCount = 0;
		s_Data->PointLightsCount = 0;
	}

	void Renderer::StartBatch()
	{
		s_Data->VertexCount = 0;
		s_Data->IndexCount = 0;
	}

	void Renderer::NextBatch()
	{
		Flush();
		StartBatch();
	}

	void Renderer::Flush()
	{
		if (s_Data->IndexCount == 0)
			return;

		s_Data->VertexBuffer->SetData(s_Data->Vertices, s_Data->VertexCount * sizeof(Vertex));
		s_Data->IndexBuffer->SetData(s_Data->Indices, s_Data->IndexCount);

		s_Data->Shader->Bind();
		s_Data->Shader->SetMat4("u_ViewProjection", s_Data->ViewProjection);

		//LIGHTING UNIFORMS
		s_Data->Shader->SetFloat("u_SceneLight.Ambient", s_Data->SceneLight.Ambient);
		s_Data->Shader->SetFloat4("u_SceneLight.Color", s_Data->SceneLight.Color);

		s_Data->Shader->SetInt("u_DirectionalLightCount", s_Data->DirLightCount);
		s_Data->Shader->SetInt("u_PointLightCount", s_Data->PointLightsCount);

		for (size_t i = 0; i < s_Data->DirLightCount; i++){
			auto dirLight = s_Data->DirectionalLights[i];
			s_Data->Shader->SetFloat3("u_DirectionalLights[" + std::to_string(i) + "].Direction", dirLight.Direction);
			s_Data->Shader->SetFloat4("u_DirectionalLights[" + std::to_string(i) + "].Color", dirLight.Color);
		}
		for (size_t i = 0; i < s_Data->PointLightsCount; i++) {
			auto pointLight = s_Data->PointLights[i];
			s_Data->Shader->SetFloat3("u_PointLights[" + std::to_string(i) + "].Position", pointLight.Position);
			s_Data->Shader->SetFloat4("u_PointLights[" + std::to_string(i) + "].Color", pointLight.Color);
			s_Data->Shader->SetFloat("u_PointLights[" + std::to_string(i) + "].Intensity", pointLight.Intensity);
			s_Data->Shader->SetFloat("u_PointLights[" + std::to_string(i) + "].Range", pointLight.Range);
		}

		//DRAWING
		s_Data->VertexArray->Bind();
		glDrawElements(GL_TRIANGLES, s_Data->IndexCount, GL_UNSIGNED_INT, nullptr);
	}
}
