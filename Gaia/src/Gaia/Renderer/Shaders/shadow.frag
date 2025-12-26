#version 450
#extension GL_EXT_nonuniform_qualifier : enable

flat layout (location = 0) in uint materialId;
layout(location = 1) in vec2 texCoord;

struct Material
{
	vec4 baseColorFactor;
	float metallicFactor;
	float roughnessFactor;
	float normalStrength;

	int baseColorTexture;
	int metallicRoughnessTexture;
	int normalTexture;
};
layout( push_constant ) uniform BufferIndices
{
	uint matBufferIndex;
	uint transformBufferIndex;
	uint mvpBufferIndex;
	uint lightParamBufferIndex;
} bufferIndices_;

layout(set = 0, binding = 1) readonly buffer materialLayout
{
	Material materials[];
} materialBuffer[];

layout(set = 0, binding = 3) uniform sampler2D textures[];

void main()
{
	Material mat = materialBuffer[bufferIndices_.matBufferIndex].materials[materialId];

	vec4 albedo = mat.baseColorTexture!=-1? texture(textures[mat.baseColorTexture], texCoord): vec4(mat.baseColorFactor);
	if (albedo.a < 0.5)
	{
		discard;
	}
}