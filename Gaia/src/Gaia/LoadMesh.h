#pragma once
//#include "Gaia/GltfLoader/tiny_gltf.h"
#include "glm/glm.hpp"
#include <glm/gtc/type_ptr.hpp>
#include "Gaia/Material.h"

struct aiMesh;
struct aiNode;
struct aiScene;
namespace Gaia
{
	struct SubMesh
	{
		std::vector<glm::vec3> Vertices;
		std::vector<glm::vec3> Normal;
		std::vector<glm::vec3> Tangent;
		std::vector<glm::vec3> BiTangent; //not needed can be calculatd in the shader
		std::vector<glm::vec2> TexCoord;
		std::vector<uint32_t> indices;
		std::vector<uint32_t> m_MaterialID; //storing material id per vertex
		std::vector<uint32_t> meshIndices; //storing mesh id per vertex

		uint32_t numVertices;
		//Bounds mesh_bounds; //sub_mesh bounds
	};
	//struct Hierarchy
	//{
	//	int parent = -1;
	//	int firstChild = -1;
	//	int nextSibling = -1;
	//	int level = -1;
	//};
	struct Transform
	{
		glm::mat4 localTransform;
		glm::mat4 globalTransform;
		int parent = -1;
		int firstChild = -1;
		int nextSibling = -1;
		int level = -1;
	};
	struct SceneBounds
	{
		glm::vec3 min = glm::vec3(std::numeric_limits<float>::max());
		glm::vec3 max = glm::vec3(std::numeric_limits<float>::lowest());
	};
	class LoadMesh
	{
	public:
		
		LoadMesh();
		LoadMesh(const std::string& Path);
		bool Load(const std::string& Path);
		void calculateSceneBounds();
		~LoadMesh();
		/*void CreateLOD(const std::string& Path, LoadType type = LoadType::LOAD_MESH);
		LoadMesh* GetLOD(int lodIndex);*/

	public:
		SceneBounds sceneBounds_;
		struct VertexAttributes {
			glm::vec4 Position;
			glm::vec2 TextureCoordinate;
			glm::vec3 Normal;
			glm::vec3 Tangent;
			uint32_t materialId;
			uint32_t meshId;
			VertexAttributes(const glm::vec4& Position, const glm::vec2& TextureCoordinate, const glm::vec3& normal = { 0,0,0 }, const glm::vec3& Tangent = { 0,0,0 }, const uint32_t& materialId = 0u, const uint32_t& meshId = 0)
			{
				this->Position = Position;
				this->TextureCoordinate = TextureCoordinate;
				Normal = normal;
				this->Tangent = Tangent;
				this->materialId = materialId;
				this->meshId = meshId;
			}
			VertexAttributes() = default;
		};
		std::string m_path;
		std::vector<std::string> m_nodeNames;
		std::unordered_map<int, SubMesh> m_subMeshes;
		std::vector<Material> pbrMaterials;
		std::vector<Transform> m_transforms;

	private:
		std::filesystem::path assetDirectory;
		const aiScene* assimpScene;
		/*tinygltf::Model model;
		tinygltf::TinyGLTF loader;*/
		int numMeshes = 0;//mesh count we get from gltf mesh
	private:
		int addNode(int parentIndex, int level); //adds a new node to the hierarchy and returns the new node index
		bool AssimpImport(const std::string& pFile);
		void AssimpProcessScene(const aiScene* scene);
		void AssimpParseSceneRec(aiNode* node, glm::mat4 nodeTransform, int Index, int parentIndex, int level);
		void AssimpLoadVertexData(int mesh_index, int hierarchyIndex);
		void AssimpLoadMatrials();
	};
}


