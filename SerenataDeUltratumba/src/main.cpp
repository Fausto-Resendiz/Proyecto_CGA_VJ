// Serenata de Ultratumba - Primer escenario base
// Adaptacion de las practicas de Computacion Grafica Avanzada.


#include <cmath>
#include <array>
#include <algorithm>
#include <cstdint>
#include <vector>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#define GLM_FORCE_RADIANS
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Headers/FirstPersonCamera.h"
#include "Headers/Model.h"
#include "Headers/Shader.h"
#include "Headers/Sphere.h"
#include "Headers/Terrain.h"
#include "Headers/Texture.h"
#include "Headers/TimeManager.h"

// IMPORTANTE: ejecutar desde D:/Proyecto_CGA_VJ/bin para que funcionen ../Textures,
// ../Shaders y ../models, igual que en el proyecto original.
namespace {
constexpr int ANCHO_VENTANA = 1280;
constexpr int ALTO_VENTANA = 720;
constexpr float TAMANO_TERRENO = 300.0f;
// Veces que se repite cada material sobre todo el terreno.
// De 50 a 6 repeticiones por eje para ampliar el patron del suelo.
constexpr float REPETICIONES_SUELO = 6.0f;

// Escalas independientes para cada tipo de sepultura.
// Lapidas1 (indice 0) y Lapidas2 (indice 1) mas grandes;
// Lapidas3 y las cruces mantienen su tamano anterior.
constexpr float MULTIPLICADOR_LAPIDAS_1 = 16.5f;
constexpr float MULTIPLICADOR_LAPIDAS_2 = 16.5f;
constexpr float MULTIPLICADOR_LAPIDAS_3 = 12.0f;
constexpr float MULTIPLICADOR_CRUCES = 9.8f;
// Maleza: mismo numero aproximado de grupos, pero mas ancha y alta.
// Escala vertical separada para conservar un aspecto de hierba crecida.
constexpr float MULTIPLICADOR_PASTO_3D = 15.0f;
constexpr float FACTOR_ALTURA_PASTO = 2.0f;

const char* RUTA_BARDA = "../models/Barda/barda.obj";

GLFWwindow* ventana = nullptr;
int anchoActual = ANCHO_VENTANA;
int altoActual = ALTO_VENTANA;
bool salir = false;

double ultimoX = 0.0;
double ultimoY = 0.0;
float desplazamientoX = 0.0f;
float desplazamientoY = 0.0f;
float deltaTime = 0.0f;

Shader shaderSkybox;
Shader shaderIluminacion;
std::shared_ptr<FirstPersonCamera> camara(new FirstPersonCamera());

Sphere esferaSkybox(20, 20);
Terrain terreno(-1, -1, TAMANO_TERRENO, 32.0f,
                "../Textures/heightmap_cementerio_alineado_blendmap.png");
Model barda;
bool bardaCargada = false;

// Los OBJ se cargan una sola vez y se dibujan con matrices independientes.
// Indices: 0 Lapidas, 1 Lapidas2, 2 Lapidas3, 3 Cruz, 4 pasto.
std::array<Model, 5> modelosDecoracion;
std::array<bool, 5> decoracionCargada = {false, false, false, false, false};
bool mostrarLapidas = true;
bool mostrarPasto3D = true;

struct DatosModelo {
    const char* archivo;
    // Punto de apoyo expresado en coordenadas originales del OBJ.
    // Se centra en X/Z y se apoya por su punto inferior tras orientar el modelo.
    glm::vec3 puntoApoyo;
    float escalaBase;
};

// Medidas obtenidas de los vertices de los OBJ originales.
// Lapidas2 YA esta acostada en el plano XZ: su cara rectangular grande
// queda horizontal. El apoyo es su Y minimo y el Z es el centro real.
const std::array<DatosModelo, 5> datosModelos = {{
    {"../models/Lapidas/Lapidas.obj", glm::vec3(-25.415f, -4.419f, 6.484f), 0.105f},
    {"../models/Lapidas/Lapidas2.obj", glm::vec3(-10.128f, -2.737f, 6.331f), 0.080f},
    {"../models/Lapidas/Lapidas3.obj", glm::vec3(9.370f, -1.703f, 7.349f), 0.130f},
    {"../models/Lapidas/Cruz.obj", glm::vec3(0.000f, -1.000f, 0.507f), 0.200f},
    {"../models/Lapidas/free grass by adam127.obj", glm::vec3(0.000f, 0.000f, 0.000f), 0.135f}
}};

struct InstanciaDecorativa {
    int modelo;  // Referencia a datosModelos
    float x, z;  // Posicion de mundo sobre el terreno
    float giroY; // Grados
    float escalaExtra; // Variacion de tamano
};

// Distribucion: 10 sepulturas espaciadas dentro de las seis zonas azules.
// Solo una zona (izquierda media) contiene exclusivamente Lapidas1:
// una lapida mayor que las demas. No se combinan tipos en esa zona.
// Indices: 0 Lapidas1, 1 Lapidas2 (horizontal), 2 Lapidas3, 3 Cruz.
//     Zona 1, superior central: una cruz.
//     Zona 2, superior derecha: dos Lapidas3.
//     Zona 3, izquierda media: SOLO una Lapidas1 grande.
//     Zona 4, derecha media: dos cruces.
//     Zona 5, inferior izquierda: dos Lapidas2 horizontales agrandadas.
//     Zona 6, inferior central: una Lapidas3 y una cruz.
const std::array<InstanciaDecorativa, 10> decoraciones = {{
    {3, -21.0f, -83.0f,   9.0f, 1.00f},

    {2,  59.0f, -72.0f, -14.0f, 0.97f},
    {2,  73.0f, -39.0f,  18.0f, 1.04f},

    // Sepultura principal de esta zona: algo mayor que las demas.
    {0,-103.0f, -43.0f,   6.0f, 1.18f},

    {3,  67.0f,  20.0f,  -9.0f, 0.96f},
    {3,  98.0f,  28.0f,  16.0f, 1.04f},

    {1,-103.0f,  77.0f,  11.0f, 1.00f},
    {1, -65.0f,  76.0f, -14.0f, 0.95f},

    {2,  21.0f,  91.0f,   7.0f, 0.98f},
    {3,  49.0f,  92.0f, -12.0f, 0.95f}
}};

// Distribucion de pasto generada en el arranque (un solo OBJ, muchas matrices).
std::vector<InstanciaDecorativa> instanciasPasto;

GLuint texturaSkybox = 0;
GLuint blendmapID = 0;
GLuint tierraSecaID = 0;
GLuint sueloRocaID = 0;
GLuint pastoSecoID = 0;
GLuint tierraRemovidaID = 0;

const GLenum carasSkybox[6] = {
    GL_TEXTURE_CUBE_MAP_POSITIVE_X,
    GL_TEXTURE_CUBE_MAP_NEGATIVE_X,
    GL_TEXTURE_CUBE_MAP_POSITIVE_Y,
    GL_TEXTURE_CUBE_MAP_NEGATIVE_Y,
    GL_TEXTURE_CUBE_MAP_POSITIVE_Z,
    GL_TEXTURE_CUBE_MAP_NEGATIVE_Z
};

// Skybox temporal original. Sustituir por las seis caras de "montes y cactus"
// cuando esten dentro de Textures/Skybox (ver instrucciones de entrega).
const std::string imagenesSkybox[6] = {
    "../Textures/mp_bloodvalley/blood-valley_ft.tga",
    "../Textures/mp_bloodvalley/blood-valley_bk.tga",
    "../Textures/mp_bloodvalley/blood-valley_up.tga",
    "../Textures/mp_bloodvalley/blood-valley_dn.tga",
    "../Textures/mp_bloodvalley/blood-valley_rt.tga",
    "../Textures/mp_bloodvalley/blood-valley_lf.tga"
};

void redimensionar(GLFWwindow*, int nuevoAncho, int nuevoAlto) {
    anchoActual = nuevoAncho;
    altoActual = nuevoAlto;
    glViewport(0, 0, anchoActual, altoActual);
}

void teclado(GLFWwindow*, int tecla, int, int accion, int) {
    if (accion != GLFW_PRESS) return;
    if (tecla == GLFW_KEY_ESCAPE) salir = true;
    if (tecla == GLFW_KEY_G) {
        mostrarLapidas = !mostrarLapidas;
        std::cout << "Lapidas: " << (mostrarLapidas ? "ON" : "OFF") << '\n';
    }
    if (tecla == GLFW_KEY_V) {
        mostrarPasto3D = !mostrarPasto3D;
        std::cout << "Pasto 3D: " << (mostrarPasto3D ? "ON" : "OFF") << '\n';
    }
}

void raton(GLFWwindow*, double x, double y) {
    desplazamientoX += static_cast<float>(x - ultimoX);
    desplazamientoY += static_cast<float>(y - ultimoY);
    ultimoX = x;
    ultimoY = y;
}

GLuint cargarTextura2D(const std::string& ruta, bool esBlendmap = false) {
    Texture imagen(ruta);
    imagen.loadImage(esBlendmap);
    const int ancho = imagen.getWidth();
    const int alto = imagen.getHeight();
    const int canales = imagen.getChannels();
    // NO convertir grises: solo RGB (3) o RGBA (4), segun lo solicitado.
    if (!imagen.getData() || ancho <= 0 || alto <= 0 || (canales != 3 && canales != 4)) {
        std::cerr << "No se pudo cargar textura RGB/RGBA: " << ruta << '\n';
        if (imagen.getData()) imagen.freeImage();
        return 0;
    }

    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, esBlendmap ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, esBlendmap ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    GLint alineacion = 4;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &alineacion);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    const GLenum formato = canales == 3 ? GL_RGB : GL_RGBA;
    glTexImage2D(GL_TEXTURE_2D, 0, formato, ancho, alto, 0,
                 formato, GL_UNSIGNED_BYTE, imagen.getData());
    glPixelStorei(GL_UNPACK_ALIGNMENT, alineacion);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, 0);
    imagen.freeImage();
    return id;
}


// Aleatorio determinista: mantiene estable la distribucion en cada ejecucion.
float variacionEstable(std::uint32_t valor) {
    valor ^= valor >> 16;
    valor *= 0x7feb352dU;
    valor ^= valor >> 15;
    valor *= 0x846ca68bU;
    valor ^= valor >> 16;
    return static_cast<float>(valor & 0x00ffffffU) / 16777215.0f;
}

// Muestreo de la imagen RGB a la misma escala X/Z del terreno.
// En el blendmap rojo = camino de Tierra_seca.jpg.
bool puntoEsCamino(const unsigned char* mapa, int ancho, int alto, int canales,
                   float x, float z) {
    if (x < -150.0f || x > 150.0f || z < -150.0f || z > 150.0f)
        return true;
    const float u = (x + TAMANO_TERRENO * 0.5f) / TAMANO_TERRENO;
    const float v = (z + TAMANO_TERRENO * 0.5f) / TAMANO_TERRENO;
    const int columna = static_cast<int>(u * (ancho - 1) + 0.5f);
    const int fila = static_cast<int>(v * (alto - 1) + 0.5f);
    const int inicio = (fila * ancho + columna) * canales;
    return mapa[inicio] > 22;  // margen para el borde suavizado del camino
}

bool posicionValidaPasto(const unsigned char* mapa, int ancho, int alto,
                         int canales, float x, float z) {
    // No poner grupos de pasto sobre el sendero ni rozando sus bordes.
    const glm::vec2 muestras[] = {
        {0.0f, 0.0f}, {-5.5f, 0.0f}, {5.5f, 0.0f},
        {0.0f, -5.5f}, {0.0f, 5.5f},
        {-4.0f, -4.0f}, {-4.0f, 4.0f}, {4.0f, -4.0f}, {4.0f, 4.0f}
    };
    for (const glm::vec2& muestra : muestras) {
        if (puntoEsCamino(mapa, ancho, alto, canales,
                          x + muestra.x, z + muestra.y))
            return false;
    }
    // Despejar el volumen de las sepulturas, sin eliminar la maleza del resto.
    // Las lapidas verticales son mas anchas que las cruces y las tapas acostadas.
    const float radioDespeje[] = {23.0f, 18.0f, 15.0f};
    for (const auto& tumba : decoraciones) {
        const float radio = tumba.modelo == 3 ? 10.0f : radioDespeje[tumba.modelo];
        const float dx = x - tumba.x;
        const float dz = z - tumba.z;
        if (dx * dx + dz * dz < radio * radio)
            return false;
    }
    return true;
}

void generarPastoDesdeBlendmap() {
    instanciasPasto.clear();
    if (!decoracionCargada[4]) return;

    Texture imagen("../Textures/blendmap_cementerio.png");
    imagen.loadImage(true);
    const unsigned char* mapa = imagen.getData();
    const int ancho = imagen.getWidth();
    const int alto = imagen.getHeight();
    const int canales = imagen.getChannels();
    if (!mapa || ancho <= 0 || alto <= 0 || (canales != 3 && canales != 4)) {
        std::cerr << "No se pudo analizar blendmap_cementerio.png para el pasto.\n";
        if (mapa) imagen.freeImage();
        return;
    }

    // Recorremos la mayor parte del interior de la barda. Separacion regular
    // con variaciones suaves para evitar filas perfectamente alineadas.
    for (int fila = 0; fila < 23; ++fila) {
        for (int columna = 0; columna < 23; ++columna) {
            const std::uint32_t clave =
                (static_cast<std::uint32_t>(fila + 41) * 73856093U) ^
                (static_cast<std::uint32_t>(columna + 43) * 19349663U);
            if (variacionEstable(clave + 11U) < 0.14f) continue;

            const float x = -121.0f + 11.0f * columna +
                            (variacionEstable(clave + 23U) - 0.5f) * 5.6f;
            const float z = -121.0f + 11.0f * fila +
                            (variacionEstable(clave + 37U) - 0.5f) * 5.6f;
            if (std::abs(x) > 120.0f || std::abs(z) > 120.0f) continue;
            if (!posicionValidaPasto(mapa, ancho, alto, canales, x, z)) continue;

            const float giro = variacionEstable(clave + 47U) * 360.0f;
            const float tamano = 0.75f + variacionEstable(clave + 59U) * 0.55f;
            instanciasPasto.push_back({4, x, z, giro, tamano});
        }
    }
    imagen.freeImage();
    std::cout << "Grupos de pasto 3D distribuidos fuera de los caminos: "
              << instanciasPasto.size() << '\n';
}

void cargarSkybox() {
    glGenTextures(1, &texturaSkybox);
    glBindTexture(GL_TEXTURE_CUBE_MAP, texturaSkybox);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    GLint alineacion = 4;
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &alineacion);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (int i = 0; i < 6; ++i) {
        Texture imagen(imagenesSkybox[i]);
        imagen.loadImage(true);
        const int canales = imagen.getChannels();
        if (imagen.getData() && (canales == 3 || canales == 4)) {
            GLenum formato = canales == 3 ? GL_RGB : GL_RGBA;
            glTexImage2D(carasSkybox[i], 0, formato,
                         imagen.getWidth(), imagen.getHeight(), 0,
                         formato, GL_UNSIGNED_BYTE, imagen.getData());
            imagen.freeImage();
        } else {
            std::cerr << "No se pudo cargar cara del skybox: " << imagenesSkybox[i] << '\n';
            if (imagen.getData()) imagen.freeImage();
        }
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, alineacion);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
}

bool inicializar() {
    if (!glfwInit()) {
        std::cerr << "No se pudo inicializar GLFW.\n";
        return false;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    ventana = glfwCreateWindow(ANCHO_VENTANA, ALTO_VENTANA,
                              "Serenata de Ultratumba - Escenario base", nullptr, nullptr);
    if (!ventana) {
        std::cerr << "No se pudo crear la ventana GLFW.\n";
        glfwTerminate();
        return false;
    }
    glfwMakeContextCurrent(ventana);
    glfwSwapInterval(1);
    glfwSetWindowSizeCallback(ventana, redimensionar);
    glfwSetKeyCallback(ventana, teclado);
    glfwSetCursorPosCallback(ventana, raton);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) {
        std::cerr << "No se pudo inicializar GLEW.\n";
        glfwDestroyWindow(ventana);
        ventana = nullptr;
        glfwTerminate();
        return false;
    }

    glViewport(0, 0, anchoActual, altoActual);
    glClearColor(0.02f, 0.03f, 0.07f, 1.0f);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);

    shaderSkybox.initialize("../Shaders/skyBox.vs", "../Shaders/skyBox.fs");
    shaderIluminacion.initialize("../Shaders/iluminacion_textura_animation.vs",
                                 "../Shaders/multipleLights.fs");

    esferaSkybox.init();
    esferaSkybox.setShader(&shaderSkybox);
    esferaSkybox.setScale(glm::vec3(20.0f));

    terreno.init();
    terreno.setShader(&shaderIluminacion);
    // Terrain(-1,-1,300,...) comienza en (-300,-300); al trasladarlo
    // 150 unidades, el mundo cubre X y Z desde -150 hasta +150.
    terreno.setPosition(glm::vec3(TAMANO_TERRENO / 2.0f, 0.0f, TAMANO_TERRENO / 2.0f));

    cargarSkybox();
    // Texturas del cementerio (mismas rutas relativas que el proyecto original).
    // Distribucion de prueba: negro = suelo de roca; rojo = tierra seca;
    // verde = pasto seco; azul = tierra removida.
    blendmapID       = cargarTextura2D("../Textures/blendmap_cementerio.png", true);
    tierraSecaID     = cargarTextura2D("../Textures/Suelo_roca.jpg");
    sueloRocaID      = cargarTextura2D("../Textures/Tierra_seca.jpg");
    pastoSecoID      = cargarTextura2D("../Textures/Pasto_seco.jpg");
    tierraRemovidaID = cargarTextura2D("../Textures/Tierra_removida.jpg");
    if (!blendmapID || !tierraSecaID || !sueloRocaID || !pastoSecoID || !tierraRemovidaID) {
        std::cerr << "Faltan archivos del blendmap o texturas en ../Textures/.\n";
    }

    // Modelo del cementerio: si aun no lo copiamos, la escena abre sin el.
    std::ifstream archivoBarda(RUTA_BARDA, std::ios::binary);
    if (archivoBarda.good()) {
        archivoBarda.close();
        barda.loadModel(RUTA_BARDA);
        barda.setShader(&shaderIluminacion);
        bardaCargada = !barda.getMeshes().empty();
        if (bardaCargada) std::cout << "Barda cargada correctamente.\n";
        else std::cerr << "El OBJ de la barda no se pudo importar.\n";
    } else {
        std::cout << "Barda pendiente: " << RUTA_BARDA << '\n';
    }

    // Modelos de lapidas, cruces y pasto: un solo loadModel por archivo.
    for (size_t i = 0; i < modelosDecoracion.size(); ++i) {
        const char* ruta = datosModelos[i].archivo;
        std::ifstream entrada(ruta, std::ios::binary);
        if (!entrada.good()) {
            std::cerr << "Modelo decorativo pendiente: " << ruta << '\n';
            continue;
        }
        entrada.close();
        modelosDecoracion[i].loadModel(ruta);
        modelosDecoracion[i].setShader(&shaderIluminacion);
        decoracionCargada[i] = !modelosDecoracion[i].getMeshes().empty();
        if (!decoracionCargada[i])
            std::cerr << "Error al importar modelo: " << ruta << '\n';
    }

    // Genera automaticamente pasto fuera de la zona roja del blendmap.
    generarPastoDesdeBlendmap();

    // Camara de inspeccion temporal. Mira hacia el interior del cementerio.
    camara->setPosition(glm::vec3(0.0f, terreno.getHeightTerrain(0.0f, 25.0f) + 6.0f, 25.0f));
    std::cout << "Controles: WASD, clic izquierdo+arrastrar, G (lapidas), "
                 "V (pasto 3D), ESC (salir).\n";
    return true;
}

void configurarIluminacion() {
    shaderIluminacion.setVectorFloat3("viewPos", glm::value_ptr(camara->getPosition()));
    // Luz de verificacion con canales RGB neutros (sin tinte azul artificial).
    // Luz temporal neutra: los valores originales eran muy azules
    // (ambient 0.19/0.21/0.29, diffuse 0.35/0.38/0.53).
    // Asi verificamos los colores reales del suelo antes del skybox nocturno final.
    shaderIluminacion.setVectorFloat3("directionalLight.light.ambient",
                                      glm::value_ptr(glm::vec3(0.28f, 0.28f, 0.28f)));
    shaderIluminacion.setVectorFloat3("directionalLight.light.diffuse",
                                      glm::value_ptr(glm::vec3(0.42f, 0.42f, 0.42f)));
    shaderIluminacion.setVectorFloat3("directionalLight.light.specular",
                                      glm::value_ptr(glm::vec3(0.23f, 0.23f, 0.23f)));
    shaderIluminacion.setVectorFloat3("directionalLight.direction",
                                      glm::value_ptr(glm::vec3(-0.6f, -1.0f, -0.4f)));
    // Sin faroles academicos ni faros del Lamborghini.
    shaderIluminacion.setInt("pointLightCount", 0);
    shaderIluminacion.setInt("spotLightCount", 0);
    shaderIluminacion.setInt("activarFaroDerecho", 0);
    shaderIluminacion.setInt("texture1", 0);
}

void dibujarTerreno() {
    shaderIluminacion.setInt("blendMap", 1);
    // El shader conserva los nombres historicos, pero ahora corresponden a:
    // textureSnow = suelo de roca (negro), textureRoad = tierra seca (rojo),
    // textureFlowers = pasto seco (verde), textureEarth = tierra removida (azul).
    shaderIluminacion.setInt("textureSnow", 2);
    shaderIluminacion.setInt("textureRoad", 3);
    shaderIluminacion.setInt("textureFlowers", 4);
    shaderIluminacion.setInt("textureEarth", 5);

    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, blendmapID);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, tierraSecaID);
    glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, sueloRocaID);
    glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, pastoSecoID);
    glActiveTexture(GL_TEXTURE5); glBindTexture(GL_TEXTURE_2D, tierraRemovidaID);

    shaderIluminacion.setInt("usarBlendmap", 1);
    shaderIluminacion.setVectorFloat2("scaleUV", REPETICIONES_SUELO, REPETICIONES_SUELO);
    glActiveTexture(GL_TEXTURE0);
    terreno.render();

    // Restaurar la configuracion de modelos normales antes de dibujar la barda.
    shaderIluminacion.setInt("usarBlendmap", 0);
    shaderIluminacion.setVectorFloat2("scaleUV", 0.0f, 0.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void dibujarBarda() {
    if (!bardaCargada) return;
    // El perimetro mantiene su ancho y profundidad (0.92 en X y Z).
    // Reducimos la altura un 15% (Y = 0.85) respecto a la escala original.
    // Nota: la puerta pertenece al mismo OBJ y tambien se reduce en Y.
    glm::mat4 matrizBarda(1.0f);
    matrizBarda = glm::translate(matrizBarda,
                                glm::vec3(0.0f, terreno.getHeightTerrain(0.0f, 0.0f), 0.0f));
    matrizBarda = glm::scale(matrizBarda, glm::vec3(0.92f, 0.85f, 0.92f));

    glActiveTexture(GL_TEXTURE0);
    // Permite visualizar caras cuya orientacion venga invertida de Blender.
    glDisable(GL_CULL_FACE);
    barda.render(matrizBarda);
    glEnable(GL_CULL_FACE);
}

// Coloca una instancia usando el centro X/Z y la base Y reales del OBJ.
// De esta forma se puede apoyar en getHeightTerrain aunque el origen del
// modelo exportado desde Blender este desplazado.
void dibujarModeloDecorativo(const InstanciaDecorativa& instancia) {
    const int indice = instancia.modelo;
    if (!decoracionCargada[indice]) return;
    const DatosModelo& info = datosModelos[indice];
    const float multiplicador = (indice == 0) ? MULTIPLICADOR_LAPIDAS_1
                              : (indice == 1) ? MULTIPLICADOR_LAPIDAS_2
                              : (indice == 2) ? MULTIPLICADOR_LAPIDAS_3
                              : (indice == 3) ? MULTIPLICADOR_CRUCES
                                              : MULTIPLICADOR_PASTO_3D;
    const float escalaFinal = info.escalaBase * multiplicador * instancia.escalaExtra;
    const float alturaTerreno = terreno.getHeightTerrain(instancia.x, instancia.z);

    glm::mat4 matriz(1.0f);
    matriz = glm::translate(matriz, glm::vec3(instancia.x, alturaTerreno, instancia.z));
    matriz = glm::rotate(matriz, glm::radians(instancia.giroY), glm::vec3(0, 1, 0));
    // El pasto se estira mas en Y que en X/Z: maleza alta, no arbustos anchos.
    if (indice == 4)
        matriz = glm::scale(matriz, glm::vec3(escalaFinal,
                                            escalaFinal * FACTOR_ALTURA_PASTO,
                                            escalaFinal));
    else
        matriz = glm::scale(matriz, glm::vec3(escalaFinal));
    // Todos los OBJ conservan su orientacion original. Lapidas2 ya esta
    // horizontal sobre XZ: su rectangulo largo queda paralelo al suelo.
    // Desplazamos el centro XZ y la base Y real antes de aplicar la escala.
    matriz = glm::translate(matriz, -info.puntoApoyo);
    glActiveTexture(GL_TEXTURE0);
    modelosDecoracion[indice].render(matriz);
}

void dibujarDecoracion() {
    shaderIluminacion.setInt("usarBlendmap", 0);
    shaderIluminacion.setInt("texture1", 0);
    glDisable(GL_CULL_FACE);

    if (mostrarLapidas) {
        for (const auto& instancia : decoraciones) {
            if (instancia.modelo != 4)
                dibujarModeloDecorativo(instancia);
        }
    }

    if (mostrarPasto3D && decoracionCargada[4]) {
        // El pasto se construye con planos cruzados y PNG RGBA.
        // Evitamos descartar sus caras por culling y respetamos su alfa.
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        // Ordenar planos transparentes de lejos a cerca de la camara.
        std::vector<const InstanciaDecorativa*> ordenPasto;
        ordenPasto.reserve(instanciasPasto.size());
        for (const auto& instancia : instanciasPasto)
            ordenPasto.push_back(&instancia);
        const glm::vec3 posicionCamara = camara->getPosition();
        std::sort(ordenPasto.begin(), ordenPasto.end(),
                  [&posicionCamara](const InstanciaDecorativa* a,
                                   const InstanciaDecorativa* b) {
            const float ax = a->x - posicionCamara.x;
            const float az = a->z - posicionCamara.z;
            const float bx = b->x - posicionCamara.x;
            const float bz = b->z - posicionCamara.z;
            return ax * ax + az * az > bx * bx + bz * bz;
        });
        for (const auto* instancia : ordenPasto)
            dibujarModeloDecorativo(*instancia);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
    glEnable(GL_CULL_FACE);
}

void dibujarSkybox() {
    glDepthFunc(GL_LEQUAL);
    glCullFace(GL_FRONT); // La esfera se observa desde adentro.
    shaderSkybox.setInt("skybox", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, texturaSkybox);
    esferaSkybox.render();
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    glCullFace(GL_BACK);
    glDepthFunc(GL_LESS);
}

void dibujarEscena() {
    // GLFW puede reportar alto/ancho cero al minimizar: evita aspect ratio invalido.
    if (anchoActual <= 0 || altoActual <= 0) return;
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    const float aspecto = static_cast<float>(anchoActual) / static_cast<float>(altoActual);
    const glm::mat4 proyeccion = glm::perspective(glm::radians(45.0f), aspecto,
                                                  0.1f, 600.0f);
    const glm::mat4 vista = camara->getViewMatrix();

    shaderIluminacion.setMatrix4("projection", 1, GL_FALSE, glm::value_ptr(proyeccion));
    shaderIluminacion.setMatrix4("view", 1, GL_FALSE, glm::value_ptr(vista));
    shaderSkybox.setMatrix4("projection", 1, GL_FALSE, glm::value_ptr(proyeccion));
    shaderSkybox.setMatrix4("view", 1, GL_FALSE,
                            glm::value_ptr(glm::mat4(glm::mat3(vista))));

    configurarIluminacion();
    dibujarTerreno();
    dibujarBarda();
    dibujarDecoracion();
    dibujarSkybox();
}

void liberarRecursos() {
    if (!ventana) return;
    if (bardaCargada) barda.destroy();
    for (size_t i = 0; i < modelosDecoracion.size(); ++i) {
        if (decoracionCargada[i]) modelosDecoracion[i].destroy();
    }
    terreno.destroy();
    esferaSkybox.destroy();
    shaderSkybox.destroy();
    shaderIluminacion.destroy();
    const GLuint texturas[] = {blendmapID, tierraSecaID, sueloRocaID, pastoSecoID, tierraRemovidaID};
    glDeleteTextures(5, texturas);
    glDeleteTextures(1, &texturaSkybox);
    glfwDestroyWindow(ventana);
    ventana = nullptr;
    glfwTerminate();
}
} // namespace

int main() {
    if (!inicializar()) return 1;
    double tiempoAnterior = glfwGetTime();
    while (!salir && !glfwWindowShouldClose(ventana)) {
        const double ahora = glfwGetTime();
        deltaTime = static_cast<float>(ahora - tiempoAnterior);
        tiempoAnterior = ahora;
        if (deltaTime > 0.05f) deltaTime = 0.05f;

        glfwPollEvents();
        if (glfwGetKey(ventana, GLFW_KEY_W) == GLFW_PRESS)
            camara->moveFrontCamera(true, deltaTime);
        if (glfwGetKey(ventana, GLFW_KEY_S) == GLFW_PRESS)
            camara->moveFrontCamera(false, deltaTime);
        if (glfwGetKey(ventana, GLFW_KEY_A) == GLFW_PRESS)
            camara->moveRightCamera(false, deltaTime);
        if (glfwGetKey(ventana, GLFW_KEY_D) == GLFW_PRESS)
            camara->moveRightCamera(true, deltaTime);
        if (glfwGetMouseButton(ventana, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS)
            camara->mouseMoveCamera(desplazamientoX, desplazamientoY, deltaTime);
        desplazamientoX = 0.0f;
        desplazamientoY = 0.0f;

        TimeManager::Instance().CalculateFrameRate(false);
        dibujarEscena();
        glfwSwapBuffers(ventana);
    }
    liberarRecursos();
    return 0;
}
