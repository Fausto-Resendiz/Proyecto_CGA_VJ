/*
 * Model.cpp
 *
 *  Created on: 13/09/2016
 *      Author: rey
 */

#include "Headers/Model.h"
#include "Headers/TimeManager.h"
#include "Headers/mathUtil.h"
#include <assimp/config.h>
#include <assimp/version.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <array>
#include <set>
#include <sstream>
#include <cstdint>
#include <cstdlib>
#include <glm/gtc/quaternion.hpp>

// Los nodos rigidos del arma son hijos de mixamorig:RightHand,
// pero no tienen pesos de skin. Se guarda el nodo original para moverlos
// con la animacion del hueso sin modificar Model.h ni Bones.cpp.
namespace {
std::map<const Mesh*, const aiNode*> g_mallasAdjuntasMariachi;


// El OBJ original mantiene los materiales Traje y Piel. El FBX de Mixamo
// conserva exactamente sus caras/vertices pero PERDIO esa asignacion.
// Clasificamos cada triangulo de la malla animada segun el OBJ original,
// conservando las coordenadas UV y los pesos esqueleto de Assimp.
std::map<const Mesh*, Mesh*> g_mallasPielMariachi;
using VerticeClave = std::array<std::int64_t, 3>;
using TrianguloClave = std::array<VerticeClave, 3>;

VerticeClave claveVertice(float x, float y, float z) {
    const double escala = 1000000.0; // OBJ esta exportado con 6 decimales
    return {{
        static_cast<std::int64_t>(std::llround(static_cast<double>(x) * escala)),
        static_cast<std::int64_t>(std::llround(static_cast<double>(y) * escala)),
        static_cast<std::int64_t>(std::llround(static_cast<double>(z) * escala))
    }};
}

TrianguloClave crearClave(VerticeClave a, VerticeClave b, VerticeClave c) {
    TrianguloClave v = {{a, b, c}};
    std::sort(v.begin(), v.end());
    return v;
}

TrianguloClave claveTrianguloAnimado(const aiMesh* malla, const aiFace& cara) {
    const aiVector3D& a = malla->mVertices[cara.mIndices[0]];
    const aiVector3D& b = malla->mVertices[cara.mIndices[1]];
    const aiVector3D& c = malla->mVertices[cara.mIndices[2]];
    return crearClave(claveVertice(a.x, a.y, a.z),
                      claveVertice(b.x, b.y, b.z),
                      claveVertice(c.x, c.y, c.z));
}

std::set<TrianguloClave> cargarTriangulosDePiel(const std::string& rutaObj) {
    std::set<TrianguloClave> triangulos;
    std::ifstream archivo(rutaObj);
    if (!archivo) {
        std::cerr << "[Mariachi] Falta " << rutaObj
                  << "; se conservara la textura de traje completa.\n";
        return triangulos;
    }
    std::vector<VerticeClave> verticesObj;
    std::string linea;
    bool esPiel = false;
    while (std::getline(archivo, linea)) {
        std::istringstream entrada(linea);
        std::string tipo;
        if (!(entrada >> tipo)) continue;
        if (tipo == "v") {
            float x = 0.0f, y = 0.0f, z = 0.0f;
            if (entrada >> x >> y >> z)
                verticesObj.push_back(claveVertice(x, y, z));
        } else if (tipo == "usemtl") {
            std::string nombre;
            entrada >> nombre;
            esPiel = (nombre == "Piel");
        } else if (tipo == "f" && esPiel) {
            std::vector<std::size_t> indices;
            std::string vertice;
            while (entrada >> vertice) {
                const std::size_t separador = vertice.find('/');
                const std::string indiceTexto = vertice.substr(0, separador);
                const long id = std::strtol(indiceTexto.c_str(), nullptr, 10);
                if (id > 0 && static_cast<std::size_t>(id) <= verticesObj.size())
                    indices.push_back(static_cast<std::size_t>(id - 1));
            }
            // Se incluyen todas las ternas de cada poligono del OBJ.
            // Assimp puede elegir otra diagonal al triangular un quad.
            for (std::size_t i = 0; i < indices.size(); ++i)
                for (std::size_t j = i + 1; j < indices.size(); ++j)
                    for (std::size_t k = j + 1; k < indices.size(); ++k)
                        triangulos.insert(crearClave(verticesObj[indices[i]],
                           verticesObj[indices[j]], verticesObj[indices[k]]));
        }
    }
    return triangulos;
}

const std::set<TrianguloClave>& consultarTriangulosPiel(const std::string& rutaObj) {
    static std::map<std::string, std::set<TrianguloClave>> cache;
    auto i = cache.find(rutaObj);
    if (i == cache.end())
        i = cache.emplace(rutaObj, cargarTriangulosDePiel(rutaObj)).first;
    return i->second;
}


float factorDeClave(double t, double inicio, double fin) {
    const double lapso = fin - inicio;
    if (lapso <= 1e-8) return 0.0f;
    return static_cast<float>(std::max(0.0, std::min(1.0, (t - inicio) / lapso)));
}

aiVector3D interpolarVector(const aiVectorKey* claves, unsigned int cantidad,
                            double tiempo, const aiVector3D& porDefecto) {
    if (!claves || cantidad == 0) return porDefecto;
    if (cantidad == 1 || tiempo <= claves[0].mTime) return claves[0].mValue;
    for (unsigned int i = 0; i + 1 < cantidad; ++i) {
        if (tiempo < claves[i + 1].mTime) {
            const float t = factorDeClave(tiempo, claves[i].mTime, claves[i + 1].mTime);
            return claves[i].mValue * (1.0f - t) + claves[i + 1].mValue * t;
        }
    }
    return claves[cantidad - 1].mValue;
}

aiQuaternion interpolarRotacion(const aiQuatKey* claves, unsigned int cantidad,
                                double tiempo) {
    if (!claves || cantidad == 0) return aiQuaternion();
    if (cantidad == 1 || tiempo <= claves[0].mTime) return claves[0].mValue;
    for (unsigned int i = 0; i + 1 < cantidad; ++i) {
        if (tiempo < claves[i + 1].mTime) {
            const float t = factorDeClave(tiempo, claves[i].mTime, claves[i + 1].mTime);
            aiQuaternion resultado;
            aiQuaternion::Interpolate(resultado, claves[i].mValue,
                                      claves[i + 1].mValue, t);
            resultado.Normalize();
            return resultado;
        }
    }
    return claves[cantidad - 1].mValue;
}

// Es el mismo algoritmo de evaluacion de nodos que usa Bones.cpp,
// pero conserva la transformacion global del nodo rigido Gun2.002.
glm::mat4 transformacionNodoAnimado(const aiScene* escena,
                                   const aiNode* nodo, int clip, float tiempoSeg) {
    if (!escena || !nodo) return glm::mat4(1.0f);
    glm::mat4 local(1.0f);
    CopyMat(nodo->mTransformation, local);
    if (escena->mNumAnimations > 0 && clip >= 0 &&
        static_cast<unsigned int>(clip) < escena->mNumAnimations) {
        const aiAnimation* anim = escena->mAnimations[clip];
        const double ticks = anim->mTicksPerSecond > 0.0 ? anim->mTicksPerSecond : 25.0;
        const double tiempo = anim->mDuration > 0.0
            ? std::fmod(static_cast<double>(tiempoSeg) * ticks, anim->mDuration) : 0.0;
        for (unsigned int i = 0; i < anim->mNumChannels; ++i) {
            const aiNodeAnim* canal = anim->mChannels[i];
            if (nodo->mName != canal->mNodeName) continue;
            const aiVector3D pos = interpolarVector(canal->mPositionKeys,
                canal->mNumPositionKeys, tiempo, aiVector3D(0, 0, 0));
            const aiVector3D esc = interpolarVector(canal->mScalingKeys,
                canal->mNumScalingKeys, tiempo, aiVector3D(1, 1, 1));
            const aiQuaternion rot = interpolarRotacion(canal->mRotationKeys,
                canal->mNumRotationKeys, tiempo);
            local = glm::translate(glm::mat4(1.0f), glm::vec3(pos.x, pos.y, pos.z))
                  * glm::mat4_cast(glm::quat(rot.w, rot.x, rot.y, rot.z))
                  * glm::scale(glm::mat4(1.0f), glm::vec3(esc.x, esc.y, esc.z));
            break;
        }
    }
    return local;
}

glm::mat4 calcularTransformacionAdjunto(const aiScene* escena,
                                       const aiNode* nodo,
                                       int clip, float tiempoSeg) {
    std::vector<const aiNode*> camino;
    for (const aiNode* n = nodo; n; n = n->mParent) camino.push_back(n);
    glm::mat4 global(1.0f);
    for (auto it = camino.rbegin(); it != camino.rend(); ++it)
        global *= transformacionNodoAnimado(escena, *it, clip, tiempoSeg);
    return global;
}
} // namespace

Model::Model() {
	this->aabb.mins.x = FLT_MAX;
	this->aabb.mins.y = FLT_MAX;
	this->aabb.mins.z = FLT_MAX;
	this->aabb.maxs.x = -FLT_MAX;
	this->aabb.maxs.y = -FLT_MAX;
	this->aabb.maxs.z = -FLT_MAX;
	this->animationIndex = 0;
}

Model::~Model() {
	for (GLuint i = 0; i < this->meshes.size(); i++){
		g_mallasAdjuntasMariachi.erase(this->meshes[i]);
		delete this->meshes[i]->bones;
		delete this->meshes[i];
	}
	for (int i = 0; i < this->textureLoaded.size(); i++)
		delete this->textureLoaded[i];
}

void Model::render(glm::mat4 parentTrans) {
    renderAtTime(parentTrans, TimeManager::Instance().GetRunningTime());
}

void Model::renderAtTime(glm::mat4 parentTrans, float tiempoAnimacionSegundos) {
	float runningTime = tiempoAnimacionSegundos;
	//float runningTime = TimeManager::Instance().DeltaTime;
	for (GLuint i = 0; i < this->meshes.size(); i++) {
		this->meshes[i]->setShader(this->getShader());
		this->meshes[i]->setPosition(this->getPosition());
		this->meshes[i]->setScale(this->getScale());
		this->meshes[i]->setOrientation(this->getOrientation());
		if(scene->mNumAnimations > 0){
			// El FBX exportado desde Blender incluye varios AnimationStacks.
			// Assimp puede importar menos clips que los declarados por el FBX:
			// evitar indice fuera de rango al usar Idle/Walk/Shooting.
			const int clipSeguro = (this->animationIndex >= 0 &&
				static_cast<unsigned int>(this->animationIndex) < scene->mNumAnimations)
				? this->animationIndex : 0;
			this->meshes[i]->bones->setAnimationIndex(clipSeguro);
			if(this->meshes[i]->bones != nullptr){
				shader_ptr->setInt("numBones", this->meshes[i]->bones->getNumBones());
				std::vector<glm::mat4> transforms;
				this->meshes[i]->bones->bonesTransform(runningTime, transforms, scene);
				for (unsigned int j = 0; j < transforms.size(); j++) {
					std::stringstream ss;
					ss << "bones[" << j << "]";
					shader_ptr->setMatrix4(ss.str(), 1, GL_FALSE,
							glm::value_ptr(m_GlobalInverseTransform * transforms[j]));
				}
			}
			else
				parentTrans = m_GlobalInverseTransform * parentTrans;
		}
        // Gun2.002 esta emparentada a RightHand en el FBX, pero NO skineada.
        // Calcular su matriz desde el esqueleto ANIMADO y el nodo del arma.
        // Se conserva intacto el render normal de las mallas con skin.
        glm::mat4 matrizMalla = parentTrans;
        const auto adjunto = g_mallasAdjuntasMariachi.find(this->meshes[i]);
        if (adjunto != g_mallasAdjuntasMariachi.end()) {
            const int clipSeguro = (this->animationIndex >= 0 &&
                static_cast<unsigned int>(this->animationIndex) < scene->mNumAnimations)
                ? this->animationIndex : 0;
            matrizMalla *= m_GlobalInverseTransform * calcularTransformacionAdjunto(
                scene, adjunto->second, clipSeguro, runningTime);
        }
        this->meshes[i]->render(matrizMalla);
		glActiveTexture(GL_TEXTURE0);
		shader_ptr->setInt("numBones", 0);
	}
}

// Calcula el punto mas adelantado del canon usando el mesh Gun2.002/Gun2.003.
// En los FBX reales recibidos, el canon termina en el EXTREMO -X del mesh.
// Se reutiliza la misma cadena de transformaciones animadas que renderAtTime
// aplica al revolver, por lo que sigue la mano incluso durante Shooting.
bool Model::getGunMuzzlePosition(const glm::mat4& matrizModelo,
                                 float tiempoAnimacionSegundos,
                                 glm::vec3& posicionMundo) const {
    if (!scene || !scene->mRootNode || scene->mNumMeshes == 0) return false;
    const aiNode* nodoArma = nullptr;
    const aiMesh* mallaArma = nullptr;
    for (const Mesh* mesh : meshes) {
        const auto it = g_mallasAdjuntasMariachi.find(mesh);
        if (it == g_mallasAdjuntasMariachi.end()) continue;
        nodoArma = it->second;
        if (!nodoArma || nodoArma->mNumMeshes == 0) continue;
        const unsigned int indice = nodoArma->mMeshes[0];
        if (indice < scene->mNumMeshes) {
            mallaArma = scene->mMeshes[indice];
            if (mallaArma && mallaArma->mNumVertices > 0) break;
        }
    }
    if (!nodoArma || !mallaArma || !mallaArma->mVertices) return false;

    float minimoX = mallaArma->mVertices[0].x;
    float maximoX = minimoX;
    for (unsigned int i = 1; i < mallaArma->mNumVertices; ++i) {
        minimoX = std::min(minimoX, mallaArma->mVertices[i].x);
        maximoX = std::max(maximoX, mallaArma->mVertices[i].x);
    }
    const float tolerancia = std::max(0.0001f, (maximoX - minimoX) * 0.01f);
    glm::vec3 extremo(0.0f);
    unsigned int cantidad = 0;
    for (unsigned int i = 0; i < mallaArma->mNumVertices; ++i) {
        const aiVector3D& v = mallaArma->mVertices[i];
        if (v.x <= minimoX + tolerancia) {
            extremo += glm::vec3(v.x, v.y, v.z);
            ++cantidad;
        }
    }
    if (cantidad == 0) return false;
    extremo /= static_cast<float>(cantidad);
    extremo.x = minimoX - 0.15f; // Apenas fuera del canon para evitar solaparlo.

    const int clipSeguro = animationIndex >= 0 &&
        static_cast<unsigned int>(animationIndex) < scene->mNumAnimations
        ? animationIndex : 0;
    const glm::mat4 armaAnimada = m_GlobalInverseTransform *
        calcularTransformacionAdjunto(scene, nodoArma, clipSeguro,
                                      tiempoAnimacionSegundos);
    posicionMundo = glm::vec3(matrizModelo * armaAnimada * glm::vec4(extremo, 1.0f));
    return std::isfinite(posicionMundo.x) &&
           std::isfinite(posicionMundo.y) &&
           std::isfinite(posicionMundo.z);
}

void Model::loadModel(const std::string & path) {
	// El ajuste se aplica a los FBX de la carpeta models/mixamo.
	// Se conserva el comportamiento original para los demas modelos.
	const bool esMixamo = path.find("/mixamo/") != std::string::npos
			|| path.find("\\mixamo\\") != std::string::npos
			|| path.find("/Momia/") != std::string::npos
			|| path.find("\\Momia\\") != std::string::npos
			|| path.find("/Mariachi/") != std::string::npos
			|| path.find("\\Mariachi\\") != std::string::npos;
	unsigned int opcionesCarga = aiProcess_Triangulate | aiProcess_FlipUVs
			| aiProcess_GenSmoothNormals | aiProcess_CalcTangentSpace;

	// Integra los pivotes del FBX en las transformaciones de los huesos.
	// Asi se evita depender de cadenas de nodos auxiliares de Assimp.
	importer.SetPropertyBool(AI_CONFIG_IMPORT_FBX_PRESERVE_PIVOTS, !esMixamo);
	if (esMixamo) {
		// El shader recibe cuatro influencias por vertice.
		// Assimp conserva las cuatro principales y normaliza sus pesos.
		importer.SetPropertyInteger(AI_CONFIG_PP_LBW_MAX_WEIGHTS, 4);
		opcionesCarga |= aiProcess_LimitBoneWeights;
		std::cout << "[Mixamo] Ajuste de importacion v1 activo. Assimp: "
				<< aiGetVersionMajor() << "." << aiGetVersionMinor() << "."
				<< aiGetVersionPatch() << std::endl;
	}
	scene = importer.ReadFile(path.c_str(), opcionesCarga);
	// Revisa errores
	if (!scene || scene->mFlags == AI_SCENE_FLAGS_INCOMPLETE
			|| !scene->mRootNode) // if is Not Zero
			{
		std::cout << "ERROR::ASSIMP:: " << importer.GetErrorString()
				<< std::endl;
		return;
	}

	if (esMixamo) {
		unsigned int maximoHuesos = 0;
		unsigned int maximoInfluencias = 0;
		for (unsigned int i = 0; i < scene->mNumMeshes; ++i) {
			const aiMesh* malla = scene->mMeshes[i];
			if (malla->mNumBones > maximoHuesos)
				maximoHuesos = malla->mNumBones;
			std::vector<unsigned int> influencias(malla->mNumVertices, 0);
			for (unsigned int j = 0; j < malla->mNumBones; ++j) {
				const aiBone* hueso = malla->mBones[j];
				for (unsigned int k = 0; k < hueso->mNumWeights; ++k) {
					const aiVertexWeight& peso = hueso->mWeights[k];
					if (peso.mWeight > 0.0f && peso.mVertexId < influencias.size())
						++influencias[peso.mVertexId];
				}
			}
			for (unsigned int j = 0; j < influencias.size(); ++j)
				if (influencias[j] > maximoInfluencias)
					maximoInfluencias = influencias[j];
		}
		std::cout << "[Mixamo] Animaciones: " << scene->mNumAnimations
				<< "; mallas: " << scene->mNumMeshes
				<< "; max. huesos por malla: " << maximoHuesos
				<< "; max. influencias por vertice: " << maximoInfluencias
				<< std::endl;
		if (scene->mNumAnimations == 0)
			std::cerr << "[Mixamo] Esta version de Assimp no importo animaciones del archivo."
					<< std::endl;
	}

	CopyMat(scene->mRootNode->mTransformation, this->m_GlobalInverseTransform);
	this->m_GlobalInverseTransform = glm::inverse(
			this->m_GlobalInverseTransform);

	// Recupera el path del directorio del archivo.
	this->directory = path.substr(0, path.find_last_of('/'));

	// Se procesa el nodo raiz recursivamente.
	this->processNode(scene->mRootNode, scene);

	// Se crea la SBB
	this->sbb.c = glm::vec3((this->aabb.mins.x + this->aabb.maxs.x) / 2.0f,
			(this->aabb.mins.y + this->aabb.maxs.y) / 2.0f,
			(this->aabb.mins.z + this->aabb.maxs.z) / 2.0f);
	this->sbb.ratio = sqrt(
			pow(this->aabb.mins.x - this->aabb.maxs.x, 2)
					+ pow(this->aabb.mins.y - this->aabb.maxs.y, 2)
					+ pow(this->aabb.mins.z - this->aabb.maxs.z, 2)) / 2.0f;


	// Se crea la obb
	this->obb.c = this->sbb.c;
	/*this->obb.e.x = aabb.maxs.x - aabb.mins.x;
	this->obb.e.y = aabb.maxs.y - aabb.mins.y;
	this->obb.e.z = aabb.maxs.z - aabb.mins.z;*/
	this->obb.e = (aabb.maxs - aabb.mins) / 2.0f;
	this->obb.u = glm::quat(0.0, 0.0, 0.0, 1);
}

void Model::processNode(aiNode* node, const aiScene* scene) {
	// Procesa cada maya del nodo actual
	for (GLuint i = 0; i < node->mNumMeshes; i++) {
		aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];
		Mesh * meshModel = this->processMesh(mesh, scene);
		Bones * bones = new Bones(meshModel->getVAO(), mesh->mNumVertices);
		bones->loadBones(i, mesh);
        meshModel->bones = bones;
        // El revolver fue parentado al hueso RightHand en Blender,
        // pero no fue skineado. Conservar el nodo de su jerarquia.
        const bool esMariachi = this->directory.find("/Mariachi") != std::string::npos
                              || this->directory.find("\\Mariachi") != std::string::npos;
        const std::string nombreNodo = node->mName.C_Str();
        if (esMariachi && mesh->mNumBones == 0 &&
            (nombreNodo.find("Gun") != std::string::npos ||
             nombreNodo.find("Revolver") != std::string::npos)) {
            g_mallasAdjuntasMariachi[meshModel] = node;
            std::cout << "[Mariachi] Arma rigida adjunta a nodo animado: "
                      << nombreNodo << std::endl;
        }
        this->meshes.push_back(meshModel);
        // Malla adicional que contiene SOLO los triangulos de piel.
        // Mismos huesos e indices de vertice que la malla principal:
        // no se pierde ninguna animacion, escala ni transformacion.
        auto piel = g_mallasPielMariachi.find(meshModel);
        if (piel != g_mallasPielMariachi.end()) {
            Mesh* mallaPiel = piel->second;
            Bones* huesosPiel = new Bones(mallaPiel->getVAO(), mesh->mNumVertices);
            huesosPiel->loadBones(i, mesh);
            mallaPiel->bones = huesosPiel;
            this->meshes.push_back(mallaPiel);
            g_mallasPielMariachi.erase(piel);
        }
	}
	for (GLuint i = 0; i < node->mNumChildren; i++) {
		this->processNode(node->mChildren[i], scene);
	}
}

Mesh * Model::processMesh(aiMesh* mesh, const aiScene* scene) {
	std::vector<AbstractModel::Vertex> vertices;
	std::vector<GLuint> indices;
	std::vector<Texture*> textures;

	// Recorre los vertices de cada maya
	for (GLuint i = 0; i < mesh->mNumVertices; i++) {
		AbstractModel::Vertex vertex;
		glm::vec3 vector;
		// Compute the AABB
		if (mesh->mVertices[i].x < aabb.mins.x)
			aabb.mins.x = mesh->mVertices[i].x;
		if (mesh->mVertices[i].x > aabb.maxs.x)
			aabb.maxs.x = mesh->mVertices[i].x;
		if (mesh->mVertices[i].y < aabb.mins.y)
			aabb.mins.y = mesh->mVertices[i].y;
		if (mesh->mVertices[i].y > aabb.maxs.y)
			aabb.maxs.y = mesh->mVertices[i].y;
		if (mesh->mVertices[i].z < aabb.mins.z)
			aabb.mins.z = mesh->mVertices[i].z;
		if (mesh->mVertices[i].z > aabb.maxs.z)
			aabb.maxs.z = mesh->mVertices[i].z;

		// Positions
		vector.x = mesh->mVertices[i].x;
		vector.y = mesh->mVertices[i].y;
		vector.z = mesh->mVertices[i].z;
		vertex.m_pos = vector;
		// Normals
		vector.x = mesh->mNormals[i].x;
		vector.y = mesh->mNormals[i].y;
		vector.z = mesh->mNormals[i].z;
		vertex.m_normal = vector;
		// Texture Coordinates
		if (mesh->mTextureCoords[0]) // Esto se ejecuta si la maya contiene texturas.
		{
			glm::vec2 vec;
			// Un vertice puede contener hasta 8 diferentes coordenadas de textura, unicamente se considera 
			// que los modelos tiene una coordenada de textura por vertice, y corresponde a la primera en el arreglo.
			vec.x = mesh->mTextureCoords[0][i].x;
			vec.y = mesh->mTextureCoords[0][i].y;
			vertex.m_tex = vec;
		} else
			vertex.m_tex = glm::vec2(0.0f, 0.0f);

		vertices.push_back(vertex);
	}
	// Se recorre cada cara de la maya (una cara es un triangulo en la maya) y recupera su correspondiente indice del vertice.
	for (GLuint i = 0; i < mesh->mNumFaces; i++) {
		aiFace face = mesh->mFaces[i];
		// Recupera todos los indices de la cara y los almacena en el vector de indices
		for (GLuint j = 0; j < face.mNumIndices; j++)
			indices.push_back(face.mIndices[j]);
	}
	// Process materials
	if (mesh->mMaterialIndex >= 0) {
		aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];
		// We assume a convention for sampler names in the shaders. Each diffuse texture should be named
		// as 'texture_diffuseN' where N is a sequential number ranging from 1 to MAX_SAMPLER_NUMBER.
		// Same applies to other texture as the following list summarizes:
		// Diffuse: texture_diffuseN
		// Specular: texture_specularN
		// Normal: texture_normalN

		// 1. Diffuse maps
		std::vector<Texture*> diffuseMaps = this->loadMaterialTextures(material,
				aiTextureType_DIFFUSE, "texture_diffuse");
		textures.insert(textures.end(), diffuseMaps.begin(), diffuseMaps.end());
		// 2. Specular maps
		std::vector<Texture*> specularMaps = this->loadMaterialTextures(material,
				aiTextureType_SPECULAR, "texture_specular");
		textures.insert(textures.end(), specularMaps.begin(),
				specularMaps.end());
		// 3. Normal maps
		std::vector<Texture*> normalMaps = this->loadMaterialTextures(material,
				aiTextureType_NORMALS, "texture_normal");
		textures.insert(textures.end(), normalMaps.begin(), normalMaps.end());
		// 4. Height maps
		std::vector<Texture*> heightMaps = this->loadMaterialTextures(material,
				aiTextureType_HEIGHT, "texture_height");
		textures.insert(textures.end(), heightMaps.begin(), heightMaps.end());
	}

    // La malla tripo_node... (cuerpo del mariachi) del FBX recibido
    // NO trae un material difuso conectado. El fragment shader de CGALib
    // lee texture1 (unidad 0), asi que sin textura se dibuja negro.
    const bool esMariachi = this->directory.find("/Mariachi") != std::string::npos
                          || this->directory.find("\\Mariachi") != std::string::npos;
    const bool esCuerpoMariachi = esMariachi && mesh->mNumBones > 0;
    bool tieneDifusa = false;
    for (Texture* t : textures)
        if (t->getType() == "texture_diffuse") { tieneDifusa = true; break; }
    if (esCuerpoMariachi && !tieneDifusa) {
        const std::string ruta = this->directory + "/TEXTURA-MARIACHI.png";
        std::ifstream archivo(ruta.c_str(), std::ios::binary);
        if (archivo.good()) {
            Texture* difusa = nullptr;
            for (Texture* t : this->textureLoaded) {
                if (t->getFileName() == ruta) { difusa = t; break; }
            }
            if (!difusa) {
                difusa = new Texture(GL_TEXTURE_2D, ruta);
                difusa->load();
                difusa->setType("texture_diffuse");
                this->textureLoaded.push_back(difusa);
            }
            // Al inicio, pues el shader original usa texture1 en unidad 0.
            textures.insert(textures.begin(), difusa);
            std::cout << "[Mariachi] Textura difusa del cuerpo: " << ruta << std::endl;
        } else {
            std::cerr << "[Mariachi] AVISO: Falta " << ruta
                      << " (el cuerpo aparecera negro hasta colocarla).\n";
        }
    }


    // Separar las CARAS, no los vertices del esqueleto: asi el traje y la piel
    // conservan sus UV individuales del FBX, que tiene una sola malla skineada.
    // Se lee el OBJ original para obtener que poligonos usan material Piel.
    std::vector<GLuint> indicesPiel;
    if (esCuerpoMariachi && mesh->mNumFaces > 0) {
        const auto& triangulosPiel = consultarTriangulosPiel(
            this->directory + "/Mariachi.obj");
        if (!triangulosPiel.empty()) {
            std::vector<GLuint> indicesTraje;
            indicesTraje.reserve(indices.size());
            indicesPiel.reserve(indices.size() / 3);
            unsigned int carasPiel = 0, carasTraje = 0;
            for (unsigned int f = 0; f < mesh->mNumFaces; ++f) {
                const aiFace& cara = mesh->mFaces[f];
                if (cara.mNumIndices != 3) continue;
                const bool piel = triangulosPiel.count(
                    claveTrianguloAnimado(mesh, cara)) > 0;
                auto& destino = piel ? indicesPiel : indicesTraje;
                for (unsigned int k = 0; k < cara.mNumIndices; ++k)
                    destino.push_back(cara.mIndices[k]);
                if (piel) ++carasPiel;
                else ++carasTraje;
            }
            if (carasPiel && carasTraje &&
                (indicesPiel.size() + indicesTraje.size() == indices.size())) {
                indices.swap(indicesTraje);
                std::cout << "[Mariachi] Caras recuperadas del OBJ: traje="
                          << carasTraje << ", piel=" << carasPiel << "\n";
            } else {
                std::cerr << "[Mariachi] No se pudo clasificar el cuerpo; "
                          << "se conserva textura del traje para evitar fallos.\n";
                indicesPiel.clear();
            }
        }
    }

    // Si la textura de piel no esta disponible, dibujar todo con el traje
    // sin perder triangulos ni crear/borrar buffers OpenGL innecesariamente.
    const std::string rutaPiel = this->directory + "/piel.jpg";
    if (!indicesPiel.empty()) {
        std::ifstream imagenPiel(rutaPiel.c_str(), std::ios::binary);
        if (!imagenPiel.good()) {
            indices.insert(indices.end(), indicesPiel.begin(), indicesPiel.end());
            indicesPiel.clear();
            std::cerr << "[Mariachi] No se encuentra " << rutaPiel
                      << ". Coloca piel.jpg en models/Mariachi/.\n";
        }
    }
    Mesh* meshModel = new Mesh(vertices, indices, textures);
    if (!indicesPiel.empty()) {
        Texture* texturaPiel = nullptr;
            for (Texture* t : this->textureLoaded)
                if (t->getFileName() == rutaPiel) { texturaPiel = t; break; }
            if (!texturaPiel) {
                texturaPiel = new Texture(GL_TEXTURE_2D, rutaPiel);
                texturaPiel->load();
                texturaPiel->setType("texture_diffuse");
                this->textureLoaded.push_back(texturaPiel);
            }
            Mesh* meshPiel = new Mesh(vertices, indicesPiel, {texturaPiel});
            g_mallasPielMariachi[meshModel] = meshPiel;
            std::cout << "[Mariachi] Textura de piel: " << rutaPiel << "\n";
    }
    return meshModel;
}

std::vector<Texture*> Model::loadMaterialTextures(aiMaterial* mat,
        aiTextureType type, std::string typeName) {
    std::vector<Texture*> textures;
    const bool esMomia = this->directory.find("/Momia") != std::string::npos
                      || this->directory.find("\\Momia") != std::string::npos;
    const bool esMariachi = this->directory.find("/Mariachi") != std::string::npos
                         || this->directory.find("\\Mariachi") != std::string::npos;

    aiString nombreMaterial;
    if (esMomia)
        mat->Get(AI_MATKEY_NAME, nombreMaterial);
    const std::string materialOriginal = esMomia
                                          ? nombreMaterial.C_Str() : "";

    for (GLuint i = 0; i < mat->GetTextureCount(type); i++) {
        aiString str;
        mat->GetTexture(type, i, &str);
        std::string archivo = str.C_Str();

        // Momiasanim@Walking.fbx tiene DOS imagenes PNG incrustadas.
        // Sus texturas declaran rutas ABSOLUTAS de Linux que no existen en
        // Windows y, segun la version de Assimp, pueden aparecer como *0/*1.
        // Reasignamos exclusivamente las texturas DIFUSAS de este personaje
        // a los PNG originales extraidos junto al FBX.
        if (esMomia && type == aiTextureType_DIFFUSE) {
            if (materialOriginal.find("material_0") != std::string::npos
                    || archivo.find("texture_0") != std::string::npos
                    || archivo == "*0") {
                archivo = "texture_0.png";
            } else if (materialOriginal.find("material_1") != std::string::npos
                    || archivo.find("texture_2") != std::string::npos
                    || archivo == "*1") {
                archivo = "texture_2.png";
            }
        }
        // Eliminar rutas antiguas en Momia/Mariachi, sin afectar Barda/Lapidas.
        // El mapeo texture_0/texture_2 sigue siendo EXCLUSIVO de Momia.
        if (esMomia || esMariachi) {
            const size_t ultimaBarra = archivo.find_last_of("/\\");
            if (ultimaBarra != std::string::npos)
                archivo = archivo.substr(ultimaBarra + 1);
        }
        const std::string rutaFinal = this->directory + '/' + archivo;

        bool cargada = false;
        for (GLuint j = 0; j < textureLoaded.size(); ++j) {
            if (textureLoaded[j]->getFileName() == rutaFinal) {
                textures.push_back(textureLoaded[j]);
                cargada = true;
                break;
            }
        }
        if (cargada) continue;

        Texture* texture = new Texture(GL_TEXTURE_2D, rutaFinal);
        texture->load();
        texture->setType(typeName);
        textures.push_back(texture);
        this->textureLoaded.push_back(texture);
        if (esMomia && type == aiTextureType_DIFFUSE)
            std::cout << "[Momia] Material " << materialOriginal
                      << ": " << str.C_Str() << " -> " << rutaFinal
                      << std::endl;
    }
    return textures;
}

bool Model::rayPicking(glm::vec3 init, glm::vec3 end, glm::vec3 &intersection) {
	return false;
}
