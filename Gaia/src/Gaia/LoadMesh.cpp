#include "pch.h"

#define TINYGLTF_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION

#include "LoadMesh.h"
#include "Log.h"
#include "Core.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include "glm/gtc/quaternion.hpp"
#include "glm/gtx/quaternion.hpp"
#include "glm/gtx/matrix_decompose.hpp"

namespace fs = std::filesystem;

#define ASSETS_FOLDER "Assets"

namespace Gaia
{ 
	LoadMesh::LoadMesh()
	{
	}
	LoadMesh::LoadMesh(const std::string& Path)
	{
		//std::filesystem::path mesh_path(Path);
		//objectName = mesh_path.stem().string();
		m_path = Path;
	}
	LoadMesh::~LoadMesh()
	{
		/*delete assimpScene;
		assimpScene = nullptr;*/
		//clear();
	}


	bool LoadMesh::Load(const std::string& Path)
	{
		fs::path assetPath{ Path };
		assetDirectory = assetPath.parent_path();
		return AssimpImport(Path);
		//calculateSceneBounds();
	}
	bool LoadMesh::AssimpImport(const std::string& pFile) {
		// Create an instance of the Importer class
		Assimp::Importer importer;

		// And have it read the given file with some example postprocessing
		// Usually - if speed is not the most important aspect for you - you'll
		// probably to request more postprocessing than we do in this example.
		assimpScene = importer.ReadFile(pFile,
			aiProcess_GenNormals |
			aiProcess_CalcTangentSpace |
			aiProcess_Triangulate);

		// If the import failed, report it
		if (nullptr == assimpScene) {
			GAIA_CORE_ERROR("MODEL LOADING ERROR :- {}",importer.GetErrorString());
			return false;
		}

		// Now we can access the file's contents.
		AssimpProcessScene(assimpScene);

		// We're done. Everything will be cleaned up by the importer destructor
		return true;
	}
	void LoadMesh::AssimpProcessScene(const aiScene* scene)
	{
		aiNode* rootNode = scene->mRootNode;

		{
			Transform root_transform{ glm::mat4(1.0),glm::mat4(1.0), -1,-1,-1,0 };
			m_transforms.push_back(root_transform);
			m_nodeNames.push_back("root");
			glm::mat4 nodetransform = glm::mat4(1.0);
			AssimpParseSceneRec(rootNode, nodetransform, 0, 0, 1);
		}

		AssimpLoadMatrials();
	}
	auto assimpToGlmMatrix = [](aiMatrix4x4& from){
			glm::mat4 to;
			to[0][0] = from.a1; to[0][1] = from.b1; to[0][2] = from.c1; to[0][3] = from.d1;
			to[1][0] = from.a2; to[1][1] = from.b2; to[1][2] = from.c2; to[1][3] = from.d2;
			to[2][0] = from.a3; to[2][1] = from.b3; to[2][2] = from.c3; to[2][3] = from.d3;
			to[3][0] = from.a4; to[3][1] = from.b4; to[3][2] = from.c4; to[3][3] = from.d4;

			return std::move(to);
	};
	void LoadMesh::AssimpParseSceneRec(aiNode* node, glm::mat4 nodeTransform, int Index, int parentIndex, int level)
	{
		glm::mat4 transform = assimpToGlmMatrix(node->mTransformation);
		//add the node to the hierarchy
		int hierarchyIndex = addNode(parentIndex, level);
		//set the local and global transforms
		m_transforms[hierarchyIndex].localTransform = transform;
		m_transforms[hierarchyIndex].globalTransform = m_transforms[parentIndex].globalTransform * transform;
		m_nodeNames[hierarchyIndex] = std::string(node->mName.C_Str());

		if (node->mNumMeshes != 0 && node->mMeshes != nullptr)
		{
			for (int i = 0; i < node->mNumMeshes; i++)
			{
				AssimpLoadVertexData(node->mMeshes[i], hierarchyIndex);

			}
		}

		for (int i = 0; i < node->mNumChildren; i++)
		{
			glm::mat4 nodetransform = glm::mat4(1.0);
			AssimpParseSceneRec(node->mChildren[i], nodetransform, i, hierarchyIndex, level+1);
		}
	}
	void LoadMesh::AssimpLoadVertexData(int mesh_index, int hierarchyIndex)
	{
		uint32_t numPrimitives = assimpScene->mMeshes[mesh_index]->mNumVertices;

		SubMesh subMesh;

		//get the total number of vertices so that I can preallocate memory for my vertex attributes
		uint32_t totalVertexCount = assimpScene->mMeshes[mesh_index]->mNumVertices;
		uint32_t totalFaces = assimpScene->mMeshes[mesh_index]->mNumFaces;

		subMesh.Vertices.reserve(sizeof(glm::vec3) * totalVertexCount);
		subMesh.Normal.reserve(sizeof(glm::vec3) * totalVertexCount);
		subMesh.Tangent.reserve(sizeof(glm::vec3) * totalVertexCount);
		subMesh.BiTangent.reserve(sizeof(glm::vec3) * totalVertexCount);
		subMesh.TexCoord.reserve(sizeof(glm::vec2) * totalVertexCount);
		subMesh.m_MaterialID.reserve(sizeof(uint32_t) * totalVertexCount);
		subMesh.meshIndices.reserve(sizeof(uint32_t) * totalVertexCount);
		subMesh.indices.reserve(sizeof(uint32_t) * totalFaces*3); //considering faces are comprised of triangles

		for (int i = 0; i < totalVertexCount; i++)
		{
			//position
			auto position = *(assimpScene->mMeshes[mesh_index]->mVertices + i);
			subMesh.Vertices.push_back(glm::vec3(position.x, position.y, position.z));

			//normal
			GAIA_ASSERT(assimpScene->mMeshes[mesh_index]->mNormals!=nullptr,"no mesh normals present");
			auto normal = *(assimpScene->mMeshes[mesh_index]->mNormals + i);
			subMesh.Normal.push_back(glm::vec3(normal.x, normal.y, normal.z));

			GAIA_ASSERT(assimpScene->mMeshes[mesh_index]->mTangents != nullptr, "no mesh tangent present");
			auto tangent = *(assimpScene->mMeshes[mesh_index]->mTangents + i);
			subMesh.Tangent.push_back(glm::vec3(tangent.x, tangent.y, tangent.z));

			GAIA_ASSERT(assimpScene->mMeshes[mesh_index]->mBitangents != nullptr, "no mesh bitangent present");
			auto bitangent = *(assimpScene->mMeshes[mesh_index]->mBitangents + i);
			subMesh.BiTangent.push_back(glm::vec3(bitangent.x, bitangent.y, bitangent.z));

			GAIA_ASSERT(assimpScene->mMeshes[mesh_index]->mTextureCoords[0] != nullptr, "no mesh texcoord0 present");
			auto texCoord = *(assimpScene->mMeshes[mesh_index]->mTextureCoords[0] + i);
			subMesh.TexCoord.push_back(glm::vec2(texCoord.x, texCoord.y));
			//TODO support other texture channels

			subMesh.m_MaterialID.push_back(assimpScene->mMeshes[mesh_index]->mMaterialIndex);
			subMesh.meshIndices.push_back(hierarchyIndex);
		}

		for (int i = 0; i < totalFaces; i++)
		{
			int totalIndices = assimpScene->mMeshes[mesh_index]->mFaces[i].mNumIndices;
			for (int j = 0; j < totalIndices; j++)
				subMesh.indices.push_back(*(assimpScene->mMeshes[mesh_index]->mFaces[i].mIndices + j));
		}

		//add new nodes
		int childIdx = addNode(hierarchyIndex, 0);
		m_nodeNames[childIdx] = assimpScene->mMeshes[mesh_index]->mName.C_Str();
		subMesh.numVertices = subMesh.Vertices.size();
		m_subMeshes.insert({ childIdx ,std::move(subMesh) });

	}
	void LoadMesh::AssimpLoadMatrials()
	{
		GAIA_CORE_INFO("num embedded textures in the model:- {}", assimpScene->mNumTextures);
		auto loadTexturePath = [&](aiTextureType type, unsigned int index, aiMaterial* material)->std::string {
			aiString aiTexturePath;
			material->GetTexture(AI_MATKEY_BASE_COLOR_TEXTURE, &aiTexturePath);
			if (aiTexturePath.length == 0)
				return "";
			fs::path texturePath = assetDirectory;
			texturePath.replace_filename(fs::path{ aiTexturePath.C_Str() });
			return texturePath.string();
		};
		int numMaterials = assimpScene->mNumMaterials;
		pbrMaterials.reserve(numMaterials);
		for (int i = 0; i < numMaterials; i++)
		{
			Material material;
			auto assimpMaterial = assimpScene->mMaterials[i];
			aiColor4D baseColor;
			assimpMaterial->Get(AI_MATKEY_COLOR_DIFFUSE, baseColor);
			float metallic;
			assimpMaterial->Get(AI_MATKEY_METALLIC_FACTOR,metallic);
			float roughness;
			assimpMaterial->Get(AI_MATKEY_ROUGHNESS_FACTOR, roughness);
			
			//diffuse
			{
				material.baseColorTexturePath = loadTexturePath(AI_MATKEY_BASE_COLOR_TEXTURE, assimpMaterial);
				GAIA_CORE_ERROR("diffuse texture Path = {}", material.baseColorTexturePath);
			}
			//roughness
			{
				material.roughnessTexturePath = loadTexturePath(AI_MATKEY_ROUGHNESS_TEXTURE, assimpMaterial);
				GAIA_CORE_ERROR("roughness texture Path = {}", material.roughnessTexturePath);
			}
			//metallic
			{
				material.metallicTexturePath = loadTexturePath(AI_MATKEY_METALLIC_TEXTURE, assimpMaterial);
				GAIA_CORE_ERROR("metallic texture Path = {}", material.metallicTexturePath);
			}
			//normal
			{
				material.normalTexturePath = loadTexturePath(aiTextureType_NORMALS, 0, assimpMaterial);
				GAIA_CORE_ERROR("normal texture Path = {}", material.normalTexturePath);
			}
			material.baseColorFactor = glm::vec4(baseColor.r, baseColor.g, baseColor.b, baseColor.a);
			material.metallicFactor = metallic;
			material.roughnessFactor = roughness;
			pbrMaterials.push_back(std::move(material));
		}
		
	}
	int LoadMesh::addNode(int parentIndex, int level)
	{
		//build the hierarchy
		int hierarchyIndex = (int)m_transforms.size();
		m_transforms.push_back(Transform{ glm::mat4(1.0) , glm::mat4(1.0) , parentIndex, -1,-1,level });
		m_nodeNames.push_back("");

		//if we didnt add a first child then add  a first child
		if (m_transforms[parentIndex].firstChild == -1)
			m_transforms[parentIndex].firstChild = hierarchyIndex;
		else {
			//if first child was already added then the new node is a sibling
			//check for empty sibling position (nextSibling == -1) then add it at that location
			int siblingIndx = m_transforms[parentIndex].firstChild;
			while (m_transforms[siblingIndx].nextSibling != -1)
			{
				siblingIndx = m_transforms[siblingIndx].nextSibling;
			}
			m_transforms[siblingIndx].nextSibling = hierarchyIndex;
		}
		return hierarchyIndex;
	}

	void LoadMesh::calculateSceneBounds()
	{
		//create world space scene bounds
		for (auto& subMesh : m_subMeshes)
		{
			for (int i = 0; i < subMesh.second.Vertices.size(); i++)
			{
				glm::mat4 modelTrans = m_transforms[subMesh.second.meshIndices[i]].globalTransform;
				glm::vec4 ws_pos = modelTrans * glm::vec4(subMesh.second.Vertices[i], 1.0);
				sceneBounds_.min = glm::min(sceneBounds_.min, glm::vec3(ws_pos));
				sceneBounds_.max = glm::max(sceneBounds_.max, glm::vec3(ws_pos));
			}
		}
	}
}