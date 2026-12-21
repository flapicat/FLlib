#include "Renderer.h"
#include <array>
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
	
		struct LightsOutput{
			vec3 diffuse;
			vec3 spec;
		};
		
		uniform bool u_LightingEnabled;

		uniform SceneLight u_SceneLight;

		uniform DirectionalLight u_DirectionalLights[4];
		uniform int u_DirectionalLightCount;

		uniform PointLight u_PointLights[16];
		uniform int u_PointLightCount;

		uniform vec3 u_CameraPosition;
		uniform float u_Shininess;
		uniform float u_SpecularStrength;

		LightsOutput CalculateDirLight(DirectionalLight light, vec3 normalizedNormal, vec3 viewDir){
			vec3 lightDir = normalize(-light.Direction);

			float diffuse = max(dot(normalizedNormal, lightDir), 0.0);

			float spec = 0.0;		
			if(diffuse>0.0){
				vec3 halfway = normalize(lightDir + viewDir);
				spec = pow(max(dot(normalizedNormal,halfway),0.0),u_Shininess) * u_SpecularStrength;
			}


			LightsOutput lOut;
			lOut.diffuse = diffuse * light.Color.rgb;
			lOut.spec = spec * light.Color.rgb;
			return lOut;
		}

		LightsOutput CalculatePosLight(PointLight light, vec3 normalizedNormal, vec3 viewDir){
			vec3 vector = light.Position - v_WorldPosition;
			float distance = length(vector);
			if (distance < 0.001 || distance >= light.Range){
				LightsOutput lOut;
				lOut.diffuse = vec3(0.0f,0.0f,0.0f);
				lOut.spec = vec3(0.0f,0.0f,0.0f);
				return lOut;
			}
			vec3 direction = vector / distance;
			float diffuse = max(dot(normalizedNormal, direction),0.0);

			float ratio = distance / light.Range;
			float falloff = clamp(1.0 - ratio * ratio, 0.0, 1.0);
			float attenuation = falloff * falloff;
			
			float spec = 0.0;		
			if(diffuse>0.0){
				vec3 halfway = normalize(direction + viewDir);
				spec = pow(max(dot(normalizedNormal,halfway),0.0),u_Shininess) * u_SpecularStrength;
				spec *= light.Intensity * attenuation;
			}

			diffuse *= light.Intensity * attenuation;

			LightsOutput lOut;
			lOut.diffuse = diffuse * light.Color.rgb;
			lOut.spec = spec * light.Color.rgb;
			return lOut;
		}

		void main()
		{
			vec3 diffuse_light = vec3(1.0f,1.0f,1.0f);
			vec3 spec_light = vec3(0.0f,0.0f,0.0f);
			if(u_LightingEnabled){
				if (dot(v_Normal, v_Normal) < 0.000001) {
				    o_Color = v_Color;
				    return;
				}
				vec3 nNormal = normalize(v_Normal);
				
				vec3 viewDir = normalize(u_CameraPosition - v_WorldPosition);

				diffuse_light = u_SceneLight.Color.rgb * u_SceneLight.Ambient;
				
				for(int i = 0 ; i < u_DirectionalLightCount ; i++){
					LightsOutput DirLight = CalculateDirLight(u_DirectionalLights[i],nNormal,viewDir);
					diffuse_light += DirLight.diffuse;
					spec_light += DirLight.spec;
				}
				for(int i = 0 ; i < u_PointLightCount ; i++){
					LightsOutput PosLight = CalculatePosLight(u_PointLights[i],nNormal,viewDir);
					diffuse_light += PosLight.diffuse;
					spec_light += PosLight.spec;
				}
			}	

			o_Color = vec4(v_Color.rgb * diffuse_light + spec_light, v_Color.a);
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
		glm::vec3 CameraPosition = glm::vec3(0.0f);

		//Lights
		SceneLight SceneLight;
		static constexpr uint32_t MaxDirectionalLights = 4;
		std::array<DirectionalLight, MaxDirectionalLights> DirectionalLights;
		uint32_t DirLightCount = 0;
		static constexpr uint32_t MaxPointLights = 16;
		std::array<PointLight, MaxPointLights> PointLights;
		uint32_t PointLightsCount = 0;

		//Sphere
		static constexpr uint32_t SphereStacks = 16;   
		static constexpr uint32_t SphereSectors = 32;  
		static constexpr uint32_t SphereVertexCount = (SphereStacks + 1) * (SphereSectors + 1);
		static constexpr uint32_t SphereIndexCount = SphereSectors * (SphereStacks - 1) * 6;
		std::array<Vertex, SphereVertexCount> SphereVertices;
		std::array<uint32_t, SphereIndexCount> SphereIndices;
	};
	static std::unique_ptr<RendererData> s_Data;

	static void BuildUnitSphere(RendererData& data)
	{
		constexpr uint32_t Stacks = RendererData::SphereStacks;
		constexpr uint32_t Sectors = RendererData::SphereSectors;
		const float pi = glm::pi<float>();

		uint32_t v = 0;
		for (uint32_t i = 0; i <= Stacks; i++)
		{
			const float phi = pi * 0.5f - pi * (float)i / Stacks;  // +90 deg (top) to -90 deg (bottom)
			const float ringRadius = cos(phi);
			const float y = sin(phi);

			for (uint32_t j = 0; j <= Sectors; j++)
			{
				const float theta = 2.0f * pi * (float)j / Sectors;
				const glm::vec3 normal = { ringRadius * cos(theta), y, -ringRadius * sin(theta) };
				data.SphereVertices[v++] = { normal, Color::White, normal };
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
					data.SphereIndices[n++] = k1;
					data.SphereIndices[n++] = k2;
					data.SphereIndices[n++] = k1 + 1;
				}
				if (i != Stacks - 1)
				{
					data.SphereIndices[n++] = k1 + 1;
					data.SphereIndices[n++] = k2;
					data.SphereIndices[n++] = k2 + 1;
				}
			}
		}
	}

	// Normals can't use the model matrix directly: a non-uniform scale would tilt them.
	// The correct matrix is the inverse-transpose of the upper 3x3. This uses the cofactor matrix,
	// which is the inverse-transpose times the determinant. It gives the same directions (after
	// fixing the sign) but doesn't break when a scale is 0, e.g. a flat floor with height 0.
	static glm::mat3 NormalMatrix(const glm::mat4& transform)
	{
		const glm::mat3 m(transform);
		glm::mat3 cofactor(glm::cross(m[1], m[2]), glm::cross(m[2], m[0]), glm::cross(m[0], m[1]));
		if (glm::dot(m[0], cofactor[0]) < 0.0f)  // the determinant: negative when the transform mirrors
			cofactor = -cofactor;
		return cofactor;
	}

	// Writes `src` into `dst` moved into world space. If `color` is set it replaces every vertex color.
	static void TransformVertices(Vertex* dst, const Vertex* src, uint32_t count, const glm::mat4& transform, const glm::vec4* color = nullptr)
	{
		const glm::mat3 normalMatrix = NormalMatrix(transform);
		for (uint32_t i = 0; i < count; i++)
		{
			dst[i].Position = glm::vec3(transform * glm::vec4(src[i].Position, 1.0f));
			dst[i].Color = color ? *color : src[i].Color;

			// Normalized here so very small objects don't fall under the shader's "no normal = unlit" check.
			// Zero normals (unlit geometry) stay zero.
			const glm::vec3 normal = normalMatrix * src[i].Normal;
			const float lengthSq = glm::dot(normal, normal);
			dst[i].Normal = lengthSq > 0.0f ? normal * glm::inversesqrt(lengthSq) : glm::vec3(0.0f);
		}
	}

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

		BuildUnitSphere(*s_Data);
	}

	void Renderer::BeginRender() {
		s_Data->ViewProjection = Globals::Camera.GetViewProjection();
		s_Data->CameraPosition = Globals::Camera.GetPosition();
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
		glm::mat4 model = glm::mat4(1.0f);
		model = glm::translate(glm::mat4(1.0f), position) * 
			    glm::scale(glm::mat4(1.0f), glm::vec3(radius));
		RenderSphere(model, color);
	}

	void Renderer::RenderSphere(const Transform& transform, const glm::vec4& color)
	{
		RenderSphere(transform.GetMatrix(), color);
	}

	void Renderer::RenderSphere(const glm::mat4& transform, const glm::vec4& color)
	{
		if (Vertex* dst = PushGeometry(RendererData::SphereVertexCount, s_Data->SphereIndices.data(), RendererData::SphereIndexCount))
			TransformVertices(dst, s_Data->SphereVertices.data(), RendererData::SphereVertexCount, transform, &color);
	}
	
	void Renderer::RenderRect(const glm::vec3& position, const glm::vec3& size, const RectColor& color)
	{
		glm::mat4 model = glm::mat4(1.0f);
		model = glm::translate(glm::mat4(1.0f), position) *
			glm::scale(glm::mat4(1.0f), size);
		RenderRect(model, color);
	}

	void Renderer::RenderRect(const Transform& transform, const RectColor& color)
	{
		RenderRect(transform.GetMatrix(), color);
	}

	void Renderer::RenderRect(const glm::mat4& transform, const RectColor& color)
	{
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

		RenderObject(vertices, 24, indices, 36, transform);
	}

	void Renderer::RenderObject(const Vertex* vertices, uint32_t vertexCount, const uint32_t* indices, uint32_t indexCount)
	{
		if (Vertex* dst = PushGeometry(vertexCount, indices, indexCount))
			std::memcpy(dst, vertices, vertexCount * sizeof(Vertex));
	}

	void Renderer::RenderObject(const Vertex* vertices, uint32_t vertexCount, const uint32_t* indices, uint32_t indexCount, const glm::mat4& transform)
	{
		if (Vertex* dst = PushGeometry(vertexCount, indices, indexCount))
			TransformVertices(dst, vertices, vertexCount, transform);
	}

	// Reserves room in the batch (flushing first if it's full), copies the indices in and
	// returns where the caller should write its `vertexCount` vertices. nullptr if it can never fit.
	Vertex* Renderer::PushGeometry(uint32_t vertexCount, const uint32_t* indices, uint32_t indexCount)
	{
		if (vertexCount > RendererData::MaxVertices || indexCount > RendererData::MaxIndices)
		{
			LOG_ERROR("Renderer::RenderObject: object too large for a batch ({} vertices, {} indices)", vertexCount, indexCount);
			return nullptr;
		}

		if (s_Data->VertexCount + vertexCount > RendererData::MaxVertices ||
			s_Data->IndexCount + indexCount > RendererData::MaxIndices) {
			NextBatch();
		}

		const uint32_t baseVertex = s_Data->VertexCount;

		for (uint32_t i = 0; i < indexCount; i++)
			s_Data->Indices[s_Data->IndexCount + i] = baseVertex + indices[i];

		s_Data->VertexCount += vertexCount;
		s_Data->IndexCount += indexCount;
		return &s_Data->Vertices[baseVertex];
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
		s_Data->Shader->SetBool("u_LightingEnabled", Globals::EnableLighting);
		s_Data->Shader->SetFloat3("u_CameraPosition", s_Data->CameraPosition);
		s_Data->Shader->SetFloat("u_Shininess", 32);
		s_Data->Shader->SetFloat("u_SpecularStrength", 0.5f);

		static bool loged = false;
		if (!loged && !Globals::EnableLighting && (s_Data->DirLightCount > 0 || s_Data->PointLightsCount > 0)) {
			loged = true;
			LOG_WARN("Lighting is disabled, change \"EnableLighting\" global variable to true");
		}
		if (Globals::EnableLighting) {
			//LIGHTING UNIFORMS
			s_Data->Shader->SetFloat("u_SceneLight.Ambient", s_Data->SceneLight.Ambient);
			s_Data->Shader->SetFloat4("u_SceneLight.Color", s_Data->SceneLight.Color);

			s_Data->Shader->SetInt("u_DirectionalLightCount", s_Data->DirLightCount);
			s_Data->Shader->SetInt("u_PointLightCount", s_Data->PointLightsCount);

			for (size_t i = 0; i < s_Data->DirLightCount; i++) {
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
		}

		//DRAWING
		s_Data->VertexArray->Bind();
		glDrawElements(GL_TRIANGLES, s_Data->IndexCount, GL_UNSIGNED_INT, nullptr);
	}
}
