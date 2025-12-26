#version 450
#extension GL_EXT_nonuniform_qualifier : enable

//shader input
flat layout (location = 0) in uint materialId;
layout(location = 1) in vec2 texCoord;
layout(location = 2) in vec4 vertexPosition;
layout(location = 3) in vec3 vertexNormal;
layout(location = 4) in vec3 vertexTangent;

#define MAX_CASCADES 8

struct Material
{
	vec4 baseColorFactor;
	float metallicFactor;
	float roughnessFactor;
	float normalStrength;

	int baseColorTexture;
	int metallicTexture;
	int roughnessTexture;
	int normalTexture;

	int pad1;
};

layout( push_constant ) uniform BufferIndices
{
	uint matBufferIndex;
	uint transformBufferIndex;
	uint mvpBufferIndex;
	uint lightParamBufferIndex;
} bufferIndices_;

layout(set = 0, binding = 1)readonly buffer materialLayout
{
	Material materials[];
} materialBuffer[];

layout(set = 0, binding = 3) uniform sampler2D textures[];


//output write
layout (location = 0) out vec4 outAlbedo;
layout (location = 1) out vec4 outMetallicRoughness;
layout (location = 2) out vec4 outNormal;

void main() 
{
	Material mat = materialBuffer[bufferIndices_.matBufferIndex].materials[materialId];
	vec4 albedo = mat.baseColorTexture!=-1? texture(textures[mat.baseColorTexture], texCoord): vec4(mat.baseColorFactor);
	if (albedo.a < 0.5)
	{
		discard;
	}
	vec4 metallicTex = mat.metallicTexture!=-1?texture(textures[mat.metallicTexture], texCoord):vec4(1.0);
	vec4 roughnessTex = mat.roughnessTexture!=-1?texture(textures[mat.roughnessTexture], texCoord):vec4(1.0);
	
	float roughness = metallicTex.r * mat.roughnessFactor;
	float metallic = roughnessTex.r * mat.metallicFactor;
	vec4 normalTex =  mat.normalTexture!=-1?texture(textures[mat.normalTexture], texCoord):vec4(1.0);

	outAlbedo = albedo;
	outMetallicRoughness = vec4(0.0,roughness,metallic,1.0);
	outNormal = vec4(vertexNormal,1.0); //todo normal mapping
}