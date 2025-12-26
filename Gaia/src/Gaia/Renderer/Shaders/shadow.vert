
#version 450
#extension GL_EXT_nonuniform_qualifier : enable

layout(location = 0) in vec4 position;
layout(location = 1) in vec2 tex_coord;
layout(location = 2) in vec3 normal;
layout(location = 3) in vec3 tangent;
layout(location = 4) in uint material_id;
layout(location = 5) in uint mesh_index;

#define MAX_CASCADES 8
flat layout (location = 0) out uint materialId;
layout(location = 1) out vec2 texCoord;

struct Transform
{
	mat4 localTransform;
	mat4 globalTransform;
	int parent;
	int firstChild;
	int nextSibling;
	int level; 
};

layout( push_constant ) uniform BufferIndices
{
	uint matBufferIndex;
	uint transformBufferIndex;
	uint mvpBufferIndex;
	uint lightParamBufferIndex;
} bufferIndices_;

layout(set = 0, binding = 0) uniform Camera
{
    mat4 view;
    mat4 projection;
	vec3 viewDir;
	vec3 camPos;
} cameraBuffer[];

layout(set = 0, binding = 1)readonly buffer transformLayout
{
    Transform objectTransform[];
} transforms[];

layout(set = 1, binding = 0) uniform LightData
{
	mat4 lightView;
	mat4 lightProjection;
	float farRanges;
	int numCascades;
} lightData;

void main()
{
	texCoord = tex_coord;
	materialId = material_id;
	//output the position of each vertex
	gl_Position = lightData.lightProjection * lightData.lightView * transforms[bufferIndices_.transformBufferIndex].objectTransform[mesh_index].globalTransform * position;
}