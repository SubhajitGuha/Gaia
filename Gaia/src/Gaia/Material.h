#pragma once
#include "glm/glm.hpp"
#include "../Gaia/Renderer/Renderer.h"

namespace Gaia
{
//gpu material structure
struct MaterialGPU
{
	glm::vec4 baseColorFactor = glm::vec4(1.0);
	float metallicFactor = 0.0;
	float roughnessFactor = 1.0;
	float normalStrength = 1.0;

	int baseColorTexture = -1;
	int metallicTexture = -1;
	int roughnessTexture = -1;
	int normalTexture = -1;

	int _pad1 = 0;
	//int _pad2 = 0;
};

struct Material
{
	glm::vec4 baseColorFactor = glm::vec4(1.0);
	float metallicFactor = 0.0;
	float roughnessFactor = 1.0;
	float normalStrength = 1.0;

	std::string baseColorTexturePath = "";
	std::string metallicTexturePath = "";
	std::string roughnessTexturePath = "";
	std::string normalTexturePath = "";

	Handle<BufferHandle> gpuMaterialBufferHandle;
};
}

