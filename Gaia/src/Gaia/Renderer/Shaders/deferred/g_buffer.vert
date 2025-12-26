
#version 450
#extension GL_EXT_nonuniform_qualifier : enable

layout(location = 0) in vec4 position;
layout(location = 1) in vec2 tex_coord;
layout(location = 2) in vec3 normal;
layout(location = 3) in vec3 tangent;
layout(location = 4) in uint material_id;
layout(location = 5) in uint mesh_index;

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

flat layout(location = 0) out uint materialId;
layout(location = 1) out vec2 texCoord;
layout(location = 2) out vec4 vertexPosition;
layout(location = 3) out vec3 vertexNormal;
layout(location = 4) out vec3 vertexTangent;


void main()
{
	//output the position of each vertex
	materialId = material_id;
	texCoord = tex_coord;
	vertexNormal = normalize(normal); //in ws
	vertexTangent = normalize(tangent); //in ws
	vertexPosition = transforms[bufferIndices_.transformBufferIndex].objectTransform[mesh_index].globalTransform * position; //in ws
	gl_Position = cameraBuffer[bufferIndices_.mvpBufferIndex].projection * cameraBuffer[bufferIndices_.mvpBufferIndex].view * vertexPosition;
}