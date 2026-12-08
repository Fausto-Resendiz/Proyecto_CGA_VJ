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
#include <map>
#include <tuple>
#include <utility>
#include <limits>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#define GLM_FORCE_RADIANS
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/quaternion.hpp>

#include "Headers/FirstPersonCamera.h"
#include "Headers/Box.h"
#include "Headers/Colisiones.h"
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
// El FBX y TODAS sus texturas externas se encuentran en models/Momia/.
const char* RUTA_MOMIA = "../models/Momia/Momiasanim@Walking.fbx";
// Clips Mixamo With Skin: misma momia, mismo rig y texturas en models/Momia/.
// Indices de este arreglo: StandUp, Punching, ReactionHit y Dying.
const std::array<const char*, 4> RUTAS_ANIM_MOMIA = {{
    "../models/Momia/Momiasanim@Zombie Stand Up.fbx",
    "../models/Momia/Momiasanim@Zombie Punching.fbx",
    "../models/Momia/Momiasanim@Zombie Reaction Hit.fbx",
    "../models/Momia/Momiasanim@Zombie Dying.fbx"
}};
// Duracion calculada desde AnimationStack.LocalStop de los FBX recibidos.
constexpr float DURACION_STAND_UP = 3.083f;
constexpr float DURACION_WALK = 4.033f;
constexpr float DURACION_PUNCH = 3.833f;
constexpr float DURACION_HIT = 2.167f;
constexpr float DURACION_DYING = 3.333f;
constexpr float VELOCIDAD_PERSECUCION_MOMIA = 10.0f;
constexpr float RANGO_DETECCION_MOMIA = 220.0f;
constexpr float RANGO_ATAQUE_MOMIA = 9.5f;
constexpr float RANGO_GOLPE_MOMIA = 10.5f;
constexpr int DANO_PUNETAZO = 12;

// Dimensiones observadas en el FBX real: la geometria mide aprox. 2.87
// unidades locales en Z, mientras el nodo del mesh aplica escala 100 y
// rotacion -90 en X. NO usar solo AABB.y para calcular su altura.
// Altura en unidades de ESTE cementerio: cruces ~20.5 y Lapidas3 ~25.
// Se afina en vivo: 1 reduce, 2 aumenta, 0 restaura.
constexpr float ALTURA_OBJETIVO_MOMIA = 22.0f;
constexpr float ESCALA_GEOMETRIA_FBX = 100.0f;
constexpr float FACTOR_AJUSTE_MOMIA = 0.75f;
// Cuerpo de la momia representado como esfera en el plano XZ.
// El radio se calcula a partir de la altura visual para mantener la
// proporcion al cambiar la escala con las teclas 1 y 2.
constexpr float RADIO_COLISION_MOMIA_BASE = 3.6f;
constexpr float MARGEN_TUMBAS = 0.8f;
constexpr float ESPESOR_COLISION_BARDA = 4.0f;

// Prototipo de protagonista: se utilizan los FBX riggeados de Mixamo.
// Toda la geometria y las texturas van DIRECTAMENTE dentro de models/Mariachi/.
// FBX reales inspeccionados: Pistol Idle tiene 0 mallas, Walking 2 (cuerpo+arma),
// Shooting 2, Death 1. Los clips restantes estan en los FBX With Skin.
// Walk: altura local del cuerpo 0.999512 y transformacion de nodo 102.72517.
// Shooting: altura local 0.999512 y nodo Y 108.08953.
// Death: altura local 0.999512 y nodo unidad (no 100); escala por separado.
// Estos factores son del contenido REAL de los FBX adjuntados, no suposiciones.
constexpr float ALTURA_OBJETIVO_MARIACHI = 21.0f;
constexpr float ALTURA_MALLA_LOCAL_MARIACHI = 0.999512f;
constexpr float ESCALA_NODO_MARIACHI_WALK = 102.725174f;
constexpr float ESCALA_NODO_MARIACHI_SHOOT = 108.089531f;
constexpr float ESCALA_NODO_MARIACHI_DEATH = 1.0f;
constexpr float RADIO_COLISION_MARIACHI = 3.3f;
constexpr float VELOCIDAD_MARIACHI = 19.0f;
constexpr float TIEMPO_DISPARO_PRUEBA = 0.65f;
constexpr float DURACION_MUERTE_MARIACHI = 3.700f; // FBX real
constexpr float DISTANCIA_CAMARA_JUEGO = 35.0f;
// Mando Xbox: mapeo estandar de GLFW 3.3 (gamepad/XInput en Windows).
// Stick izquierdo = mover, derecho = camara; RT = animacion de disparo.
constexpr float ZONA_MUERTA_STICK = 0.19f;
constexpr float SENSIBILIDAD_CAMARA_XBOX_X = 2.7f;  // radianes/segundo
constexpr float SENSIBILIDAD_CAMARA_XBOX_Y = 1.8f;
constexpr float UMBRAL_GATILLO_DISPARO = 0.45f;
constexpr float ZOOM_MANDO_POR_SEGUNDO = 24.0f;
constexpr float CORRECCION_ORIENTACION_MARIACHI = 0.0f; // J: giro temporal de 180 grados

const std::array<const char*, 4> RUTAS_MARIACHI = {{
    "../models/Mariachi/Mariachi@Pistol Idle.fbx",
    "../models/Mariachi/Mariachi@Pistol Walk.fbx",
    "../models/Mariachi/Mariachi@Shooting.fbx",
    "../models/Mariachi/Mariachi@Death From Back Headshot.fbx"
}};
const std::array<const char*, 4> NOMBRES_ANIMACIONES_MARIACHI = {{
    "Pistol Idle", "Pistol Walk", "Shooting", "Death From Back Headshot"
}};

// Cambiar a 0 o 180 si el personaje avanza mirando hacia atras.
constexpr float CORRECCION_ORIENTACION_MOMIA = 0.0f;

GLFWwindow* ventana = nullptr;
int anchoActual = ANCHO_VENTANA;
int altoActual = ALTO_VENTANA;
bool salir = false;

double ultimoX = 0.0;
double ultimoY = 0.0;
float desplazamientoX = 0.0f;
float desplazamientoY = 0.0f;
float deltaTime = 0.0f;

// Una sola lectura del mando por frame. No modifica ni sustituye teclado/raton.
struct EntradaXbox {
    bool disponible = false;
    int joystick = -1;
    glm::vec2 stickIzquierdo = glm::vec2(0.0f);  // X derecha, Y abajo
    glm::vec2 stickDerecho = glm::vec2(0.0f);    // X derecha, Y abajo
    bool gatilloDerecho = false;
    bool botonVer = false;         // View/Back, para mostrar colisionadores
    bool botonLB = false;          // Zoom cercano
    bool botonRB = false;          // Zoom lejano
};
EntradaXbox mandoXbox;
int ultimoMandoDetectado = -2;  // -2: aun no se comprobo
bool botonVerAnterior = false;
bool mostrarLecturasMando = false;  // F8: diagnostico opcional de ejes.
double proximoRegistroMando = 0.0;

Shader shaderSkybox;
Shader shaderIluminacion;
Shader shaderColision; // Dibuja colisionadores al pulsar C.
Box cajaColision;
Sphere esferaColision(12, 12);
bool mostrarColisionadores = false;
std::shared_ptr<FirstPersonCamera> camara(new FirstPersonCamera());

Sphere esferaSkybox(20, 20);
Terrain terreno(-1, -1, TAMANO_TERRENO, 32.0f,
                "../Textures/heightmap_cementerio_alineado_blendmap.png");
Model barda;
bool bardaCargada = false;
Model modeloMomia;
std::array<Model, 4> animacionesExtraMomia;
std::array<bool, 4> animacionExtraDisponible = {{false, false, false, false}};
bool momiaCargada = false;
bool mostrarMomias = true;
float escalaMomia = 1.0f;
float escalaMomiaInicial = 1.0f;

enum class AnimacionMariachi { Idle = 0, Walk = 1, Shoot = 2, Death = 3 };
std::array<Model, 4> modelosMariachi;
std::array<bool, 4> mariachiClipsCargados = {{false, false, false, false}};
bool mariachiCargado = false;
bool mostrarMariachi = true;
float escalaMariachi = 1.0f;
float escalaMariachiInicial = 1.0f;
float ajusteOrientacionMariachi = 0.0f;

struct EstadoMariachi {
    glm::vec2 posicion = glm::vec2(0.0f, 48.0f); // X,Z; sobre el sendero central
    float giroY = 180.0f;
    AnimacionMariachi animacion = AnimacionMariachi::Idle;
    float segundosDisparo = 0.0f;
    bool muerto = false;  // K: prueba temporal de muerte, R: reinicio
    int vida = 100;        // Salud funcional: golpes de momias descuentan vida.
    float segundosMuerte = 0.0f;
};
EstadoMariachi mariachi;
// Inicialmente seguimiento al personaje. F alterna con camara libre.
bool camaraSeguimiento = true;
float anguloCamaraJuego = 0.0f; // 0 = observa desde +Z hacia -Z
float inclinacionCamaraJuego = glm::radians(18.0f);
float distanciaCamaraJuego = DISTANCIA_CAMARA_JUEGO;
glm::vec3 posicionCamaraDibujo(0.0f);
// Centro horizontal y apoyo de pies del FBX; calculados desde el AABB.
glm::vec3 apoyoMomia(0.0f);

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

// Posiciones iniciales conocidas libres. Se conservan de las patrullas previas.
// Ahora las momias se acercan al mariachi con IA sencilla y deteccion de choques.
struct PatrullaMomia {
    glm::vec2 inicio;
    glm::vec2 fin;
    float rapidez;
    float desfase;
};
const std::array<PatrullaMomia, 3> patrullasMomias = {{
    {{-12.0f,   8.0f}, { 12.0f,   8.0f}, 2.6f, 12.0f},
    {{-65.0f, -12.0f}, {-35.0f, -12.0f}, 2.3f,  7.0f},
    {{ 43.0f, -28.0f}, { 72.0f, -28.0f}, 2.6f, 14.0f}
}};

enum class FaseMomia { Levantarse, Perseguir, Atacar, Reaccionar, Morir };
struct EstadoMomia {
    glm::vec2 posicion = glm::vec2(0.0f);
    bool haciaFin = true;
    float giroY = 0.0f;
    bool inicializada = false;
    bool obstaculoAnterior = false;
    FaseMomia fase = FaseMomia::Levantarse;
    float tiempoFase = 0.0f;
    bool golpeRegistrado = false;
};
std::array<EstadoMomia, 3> estadosMomias;

void cambiarFaseMomia(EstadoMomia& estado, FaseMomia nueva) {
    estado.fase = nueva;
    estado.tiempoFase = 0.0f;
    estado.golpeRegistrado = false;
}

// OBB estaticas del escenario: 4 lados de barda y 10 sepulturas.
// No se crean cajas para maleza, suelo ni skybox.
struct ObstaculoEscenario {
    std::string nombre;
    AbstractModel::OBB caja;
    bool esSepultura = false;
};
std::vector<ObstaculoEscenario> obstaculosEscenario;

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

void inicializarEstadosMomias(); // R reinicia tambien las oleadas de prueba.

void teclado(GLFWwindow*, int tecla, int, int accion, int) {
    if (accion != GLFW_PRESS) return;
    if (tecla == GLFW_KEY_ESCAPE) salir = true;
    if (tecla == GLFW_KEY_F8) {
        mostrarLecturasMando = !mostrarLecturasMando;
        std::cout << "[Mando Xbox] Diagnostico de ejes: "
                  << (mostrarLecturasMando ? "ON" : "OFF") << '\n';
    }
    if (tecla == GLFW_KEY_G) {
        mostrarLapidas = !mostrarLapidas;
        std::cout << "Lapidas: " << (mostrarLapidas ? "ON" : "OFF") << '\n';
    }
    if (tecla == GLFW_KEY_V) {
        mostrarPasto3D = !mostrarPasto3D;
        std::cout << "Pasto 3D: " << (mostrarPasto3D ? "ON" : "OFF") << '\n';
    }
    if (tecla == GLFW_KEY_C) {
        mostrarColisionadores = !mostrarColisionadores;
        std::cout << "Visualizar colisionadores: "
                  << (mostrarColisionadores ? "ON" : "OFF") << '\n';
    }
    if (tecla == GLFW_KEY_F) {
        camaraSeguimiento = !camaraSeguimiento;
        std::cout << "[Camara] " << (camaraSeguimiento ? "Seguimiento del mariachi" : "Libre de inspeccion") << '\n';
    }
    if (tecla == GLFW_KEY_J) {
        ajusteOrientacionMariachi = (ajusteOrientacionMariachi == 0.0f) ? 180.0f : 0.0f;
        std::cout << "[Mariachi] Correccion frontal: " << ajusteOrientacionMariachi << " grados\n";
    }
    if (tecla == GLFW_KEY_R && mariachiCargado) {
        mariachi.muerto = false;
        mariachi.vida = 100;
        mariachi.segundosDisparo = 0.0f;
        mariachi.segundosMuerte = 0.0f;
        mariachi.animacion = AnimacionMariachi::Idle;
        inicializarEstadosMomias();
        glfwSetWindowTitle(ventana, "Serenata de Ultratumba - Vida: 100/100");
        std::cout << "[Juego] Mariachi con 100 HP y momias reiniciadas.\n";
    }
    if (tecla == GLFW_KEY_K && mariachiCargado && mariachiClipsCargados[3]) {
        mariachi.muerto = true;
        mariachi.vida = 0;
        mariachi.segundosMuerte = 0.0f;
        mariachi.animacion = AnimacionMariachi::Death;
        std::cout << "[Mariachi] Prueba de animacion de muerte (K), R reinicia.\n";
    }
    if (tecla == GLFW_KEY_H) {
        mostrarMariachi = !mostrarMariachi;
        std::cout << "[Mariachi] Visible: " << (mostrarMariachi ? "ON" : "OFF") << '\n';
    }
    if (mariachiCargado && tecla == GLFW_KEY_7) {
        escalaMariachi *= 0.9f;
        std::cout << "[Mariachi] Nueva escala: " << escalaMariachi << '\n';
    }
    if (mariachiCargado && tecla == GLFW_KEY_8) {
        escalaMariachi /= 0.9f;
        std::cout << "[Mariachi] Nueva escala: " << escalaMariachi << '\n';
    }
    if (mariachiCargado && tecla == GLFW_KEY_9) {
        escalaMariachi = escalaMariachiInicial;
        std::cout << "[Mariachi] Escala restaurada: " << escalaMariachi << '\n';
    }
    if (tecla == GLFW_KEY_M) {
        mostrarMomias = !mostrarMomias;
        std::cout << "Momias: " << (mostrarMomias ? "ON" : "OFF") << '\n';
    }
    // Pruebas manuales de los clips adicionales: momia mas cercana.
    // B = reaccionar a impacto; N = morir; R = restablecer la escena.
    if (momiaCargada && (tecla == GLFW_KEY_B || tecla == GLFW_KEY_N)) {
        const bool esMuerte = tecla == GLFW_KEY_N;
        const int clip = esMuerte ? 3 : 2;
        if (animacionExtraDisponible[clip]) {
            size_t elegida = estadosMomias.size();
            float mejor = std::numeric_limits<float>::max();
            for (size_t i = 0; i < estadosMomias.size(); ++i) {
                if (!estadosMomias[i].inicializada ||
                    estadosMomias[i].fase == FaseMomia::Morir) continue;
                const float distancia = glm::distance(estadosMomias[i].posicion, mariachi.posicion);
                if (distancia < mejor) { mejor = distancia; elegida = i; }
            }
            if (elegida < estadosMomias.size()) {
                cambiarFaseMomia(estadosMomias[elegida],
                                 esMuerte ? FaseMomia::Morir : FaseMomia::Reaccionar);
                std::cout << "[Momia " << elegida + 1 << "] "
                          << (esMuerte ? "Dying" : "Reaction Hit") << " (prueba).\n";
            }
        }
    }
    // Ajustar la escala de las tres momias en vivo sin moverlas del terreno.
    if (momiaCargada && tecla == GLFW_KEY_1) {
        escalaMomia *= FACTOR_AJUSTE_MOMIA;
        std::cout << "[Momia] Escala reducida: " << escalaMomia << '\n';
    }
    if (momiaCargada && tecla == GLFW_KEY_2) {
        escalaMomia /= FACTOR_AJUSTE_MOMIA;
        std::cout << "[Momia] Escala aumentada: " << escalaMomia << '\n';
    }
    if (momiaCargada && tecla == GLFW_KEY_0) {
        escalaMomia = escalaMomiaInicial;
        std::cout << "[Momia] Escala restaurada: " << escalaMomia << '\n';
    }
}

// Zoom de tercera persona: rueda del raton (conserva la camara de inspeccion).
void ruedaRaton(GLFWwindow*, double, double desplazamiento) {
    if (camaraSeguimiento && mariachiCargado)
        distanciaCamaraJuego = glm::clamp(distanciaCamaraJuego -
                                          static_cast<float>(desplazamiento) * 3.5f,
                                          24.0f, 75.0f);
}

void raton(GLFWwindow*, double x, double y) {
    desplazamientoX += static_cast<float>(x - ultimoX);
    desplazamientoY += static_cast<float>(y - ultimoY);
    ultimoX = x;
    ultimoY = y;
}

// Filtra el ruido del stick y conserva la intensidad de movimiento analogico.
// Se normaliza la pareja completa, no cada eje por separado, para evitar
// que mover en diagonal sea mas rapido que mover en linea recta.
glm::vec2 aplicarZonaMuerta(const glm::vec2& entrada) {
    const float longitud = glm::length(entrada);
    if (longitud <= ZONA_MUERTA_STICK) return glm::vec2(0.0f);
    const float magnitud = glm::clamp((longitud - ZONA_MUERTA_STICK) /
                                        (1.0f - ZONA_MUERTA_STICK), 0.0f, 1.0f);
    return (entrada / longitud) * magnitud;
}

// El mapeo de GLFW gamepad unifica los nombres de sticks/gatillos/botones
// entre mandos Xbox compatibles, sin depender de la numeracion de ejes HID.
// Si Windows lo detecta como joystick pero NO como gamepad, no se hacen
// suposiciones sobre el orden de ejes: se informa por consola.
void leerMandoXbox() {
    GLFWgamepadstate estado = {};
    int conectado = -1;
    for (int id = GLFW_JOYSTICK_1; id <= GLFW_JOYSTICK_LAST; ++id) {
        if (glfwJoystickIsGamepad(id) == GLFW_TRUE &&
            glfwGetGamepadState(id, &estado) == GLFW_TRUE) {
            conectado = id;
            break;
        }
    }

    if (conectado != ultimoMandoDetectado) {
        if (conectado != -1) {
            const char* nombre = glfwGetGamepadName(conectado);
            std::cout << "[Mando Xbox] Conectado y reconocido por GLFW: "
                      << (nombre ? nombre : "Gamepad compatible") << '\n';
            glfwSetWindowTitle(ventana, "Serenata de Ultratumba - Mando Xbox conectado");
        } else if (ultimoMandoDetectado != -2) {
            std::cout << "[Mando Xbox] Desconectado. Teclado y raton disponibles.\n";
        } else {
            std::cout << "[Mando Xbox] No hay gamepad reconocido; se puede "
                         "conectar con el juego abierto.\n";
        }
        if (conectado == -1)
            glfwSetWindowTitle(ventana, "Serenata de Ultratumba - Escenario base (sin mando)");
        ultimoMandoDetectado = conectado;
    }

    mandoXbox = EntradaXbox{};
    if (conectado < 0) {
        botonVerAnterior = false;
        return;
    }
    mandoXbox.disponible = true;
    mandoXbox.joystick = conectado;
    mandoXbox.stickIzquierdo = aplicarZonaMuerta(glm::vec2(
        estado.axes[GLFW_GAMEPAD_AXIS_LEFT_X],
        estado.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]));
    mandoXbox.stickDerecho = aplicarZonaMuerta(glm::vec2(
        estado.axes[GLFW_GAMEPAD_AXIS_RIGHT_X],
        estado.axes[GLFW_GAMEPAD_AXIS_RIGHT_Y]));
    // Los gatillos mapeados por GLFW van de -1 (suelto) a +1 (presionado).
    // El umbral tambien es seguro para controladores que reportan 0 en reposo.
    mandoXbox.gatilloDerecho =
        estado.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] > UMBRAL_GATILLO_DISPARO;
    mandoXbox.botonVer = (estado.buttons[GLFW_GAMEPAD_BUTTON_BACK] == GLFW_PRESS);
    mandoXbox.botonLB = (estado.buttons[GLFW_GAMEPAD_BUTTON_LEFT_BUMPER] == GLFW_PRESS);
    mandoXbox.botonRB = (estado.buttons[GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER] == GLFW_PRESS);

    // Un cambio por pulsacion; no activar/desactivar C decenas de veces.
    if (mandoXbox.botonVer && !botonVerAnterior) {
        mostrarColisionadores = !mostrarColisionadores;
        std::cout << "[Mando Xbox] Colisionadores: "
                  << (mostrarColisionadores ? "ON" : "OFF") << '\n';
    }
    botonVerAnterior = mandoXbox.botonVer;

    // F8 imprime una muestra cada 0.6s para confirmar ejes sin inundar la consola.
    const double ahora = glfwGetTime();
    if (mostrarLecturasMando && ahora >= proximoRegistroMando) {
        proximoRegistroMando = ahora + 0.6;
        std::cout << "[Xbox] L=(" << mandoXbox.stickIzquierdo.x << ", "
                  << mandoXbox.stickIzquierdo.y << ") R=("
                  << mandoXbox.stickDerecho.x << ", "
                  << mandoXbox.stickDerecho.y << ") RT="
                  << estado.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] << '\n';
    }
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

// Se implementan despues de la carga de texturas; aqui solo se declaran.
void construirColisionadoresEscenario();
bool colisionaConEscenario(const glm::vec2& posicion, float radio,
                          std::string* obstaculoEncontrado = nullptr);
void inicializarEstadosMomias();
void actualizarMomias(float dt);
void cargarMariachi();
void actualizarMariachi(float dt);
void dibujarMariachi();
glm::mat4 calcularVistaActual();
void dibujarColisionadores(const glm::mat4& vista, const glm::mat4& proyeccion);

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
    glfwSetScrollCallback(ventana, ruedaRaton);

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
    shaderColision.initialize("../Shaders/colorShader.vs", "../Shaders/colorShader.fs");
    cajaColision.init();
    cajaColision.setShader(&shaderColision);
    cajaColision.setColor(glm::vec4(0.9f, 0.25f, 0.15f, 1.0f));
    esferaColision.init();
    esferaColision.setShader(&shaderColision);
    esferaColision.setColor(glm::vec4(0.15f, 0.85f, 0.4f, 1.0f));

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

    // Importa una sola vez el FBX riggeado con su clip Walking.
    // IMPORTANTE: en CGALib/src/Model.cpp activar la correccion Mixamo tambien
    // para /Momia/ (se incluye un parche de referencia por separado).
    std::ifstream archivoMomia(RUTA_MOMIA, std::ios::binary);
    if (archivoMomia.good()) {
        archivoMomia.close();
        modeloMomia.loadModel(RUTA_MOMIA);
        modeloMomia.setShader(&shaderIluminacion);
        modeloMomia.setAnimationIndex(0); // Primer clip de Walking del FBX.
        momiaCargada = !modeloMomia.getMeshes().empty();
        if (momiaCargada) {
            const auto& limites = modeloMomia.getAAbb();
            const glm::vec3 dimensiones = limites.maxs - limites.mins;
            // Assimp puede preservar la geometria local del FBX (2.87 unidades)
            // y aplicar la escala 100 dentro de los nodos del esqueleto;
            // o puede incluirla previamente en las posiciones de los vertices.
            // Se detecta el segundo caso para no aplicar el factor dos veces.
            const float dimensionMayor = std::max(dimensiones.x,
                                         std::max(dimensiones.y, dimensiones.z));
            const float factorNodo = dimensionMayor > 20.0f
                                     ? 1.0f : ESCALA_GEOMETRIA_FBX;
            if (dimensionMayor > 0.0001f && std::isfinite(dimensionMayor)) {
                escalaMomia = ALTURA_OBJETIVO_MOMIA / (dimensionMayor * factorNodo);
            } else {
                escalaMomia = 0.075f;
                std::cerr << "[Momia] Dimensiones no validas; usar teclas 1/2 "
                             "para calibrar la escala.\n";
            }
            escalaMomiaInicial = escalaMomia;
            // En este FBX el apoyo original esta cerca de Z=0 antes del giro
            // -90 de su nodo: evitar compensaciones incorrectas usando AABB.y.
            apoyoMomia = glm::vec3(0.0f);
            std::cout << "[Momia] AABB XYZ: " << dimensiones.x << ", "
                      << dimensiones.y << ", " << dimensiones.z
                      << "; escala del nodo FBX: " << factorNodo
                      << "; escala final OpenGL: " << escalaMomia
                      << "; objetivo " << ALTURA_OBJETIVO_MOMIA
                      << " unidades; 3 patrullas activas.\n";
        } else {
            std::cerr << "[Momia] Assimp no pudo generar mallas del FBX.\n";
        }
    } else {
        std::cerr << "[Momia] No se encontro: " << RUTA_MOMIA << '\n';
    }

    // Clips de momia con el mismo esqueleto (FBX With Skin).
    // El modelo original Walking se conserva para evitar regresiones visuales.
    for (size_t i = 0; i < RUTAS_ANIM_MOMIA.size(); ++i) {
        std::ifstream fbx(RUTAS_ANIM_MOMIA[i], std::ios::binary);
        if (!fbx.good()) {
            std::cerr << "[Momia] Falta animacion: " << RUTAS_ANIM_MOMIA[i] << '\n';
            continue;
        }
        fbx.close();
        animacionesExtraMomia[i].loadModel(RUTAS_ANIM_MOMIA[i]);
        animacionesExtraMomia[i].setShader(&shaderIluminacion);
        animacionesExtraMomia[i].setAnimationIndex(0);
        animacionExtraDisponible[i] = !animacionesExtraMomia[i].getMeshes().empty();
        std::cout << "[Momia] Clip " << (i + 1) << " ("
                  << (animacionExtraDisponible[i] ? "OK" : "ERROR") << "): "
                  << RUTAS_ANIM_MOMIA[i] << '\n';
    }

    // Cargamos los cuatro clips del protagonista de manera independiente.
    // Si falta alguno, el resto sigue funcionando para la primera prueba.
    cargarMariachi();

    // Las cajas se calculan una vez usando las mismas transformaciones
    // que dibujan las sepulturas y la barda.
    construirColisionadoresEscenario();
    inicializarEstadosMomias();
    // Buscar un punto libre para el protagonista si la posicion inicial cae
    // accidentalmente sobre una sepultura.
    if (mariachiCargado && colisionaConEscenario(mariachi.posicion, RADIO_COLISION_MARIACHI)) {
        for (int desplazamiento = 0; desplazamiento < 18; ++desplazamiento) {
            const glm::vec2 candidato(0.0f, 52.0f + desplazamiento * 4.0f);
            if (!colisionaConEscenario(candidato, RADIO_COLISION_MARIACHI)) {
                mariachi.posicion = candidato;
                break;
            }
        }
    }

    // Genera automaticamente pasto fuera de la zona roja del blendmap.
    generarPastoDesdeBlendmap();

    // Camara de inspeccion temporal. Mira hacia el interior del cementerio.
    camara->setPosition(glm::vec3(0.0f, terreno.getHeightTerrain(0.0f, 25.0f) + 6.0f, 25.0f));
    std::cout << "[Mando Xbox] Stick izq: caminar; stick der: camara; RT: disparar; "
                 "LB/RB: zoom; View/Back: colisionadores; F8: leer ejes. "
                 "Teclado y raton siguen disponibles.\n";
    std::cout << "[IA] Las momias se levantan, persiguen, golpean y descuentan "
                 << DANO_PUNETAZO << " HP por golpe. B=Hit, N=Dying, R=reinicio.\n";
    std::cout << "Controles: WASD (mariachi), clic izquierdo+arrastrar (camara), "
                 "F (camara libre/tercera persona), ESPACIO (disparo animado de prueba), "
                 "K (muerte de prueba), R (reiniciar), H (ocultar mariachi), "
                 "7/8/9 (escala mariachi), rueda (zoom), J (invertir frente), G (lapidas), "
                 "V (pasto 3D), M (momias), 1 (menos tamano momias), "
                 "2 (mas tamano), 0 (restaurar), C (cajas de colision), "
                 "B (Hit momia), N (Death momia), R (reiniciar vida+momias), ESC (salir).\n";
    return true;
}

void configurarIluminacion() {
    shaderIluminacion.setVectorFloat3("viewPos", glm::value_ptr(posicionCamaraDibujo));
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

// Crea una OBB que cubre el volumen horizontal de una sepultura real.
// Su altura se ignora al colisionar, porque la momia usa un SBB a ras del
// plano XZ. Esto equivale a una prueba circulo/rectangulo orientado 2D.
AbstractModel::OBB crearCajaSepultura(const InstanciaDecorativa& instancia) {
    const int indice = instancia.modelo;
    const DatosModelo& datos = datosModelos[indice];
    const float mult = indice == 0 ? MULTIPLICADOR_LAPIDAS_1
                     : indice == 1 ? MULTIPLICADOR_LAPIDAS_2
                     : indice == 2 ? MULTIPLICADOR_LAPIDAS_3
                                   : MULTIPLICADOR_CRUCES;
    const float escala = datos.escalaBase * mult * instancia.escalaExtra;
    const auto& local = modelosDecoracion[indice].getAAbb();
    const glm::vec3 centroLocal = (local.mins + local.maxs) * 0.5f;
    const glm::vec3 tamanoLocal = glm::abs(local.maxs - local.mins);
    const glm::quat rotacion = glm::angleAxis(glm::radians(instancia.giroY),
                                              glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::vec3 offset = rotacion * ((centroLocal - datos.puntoApoyo) * escala);
    AbstractModel::OBB caja;
    caja.c = glm::vec3(instancia.x + offset.x, 0.0f, instancia.z + offset.z);
    caja.e = glm::vec3(std::max(1.5f, tamanoLocal.x * escala * 0.5f + MARGEN_TUMBAS),
                      10.0f,
                      std::max(1.5f, tamanoLocal.z * escala * 0.5f + MARGEN_TUMBAS));
    caja.u = rotacion;
    return caja;
}

// OBB rectangular sin giro, orientada en los ejes del mundo.
AbstractModel::OBB cajaMuro(float centroX, float centroZ, float mitadX, float mitadZ) {
    AbstractModel::OBB caja;
    caja.c = glm::vec3(centroX, 0.0f, centroZ);
    caja.e = glm::vec3(mitadX, 10.0f, mitadZ);
    caja.u = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
    return caja;
}

void construirColisionadoresEscenario() {
    obstaculosEscenario.clear();
    if (bardaCargada) {
        // El modelo se dibuja con escala (0.92, 0.85, 0.92), sin rotar.
        // Su AABB global define los cuatro limites externos. NO usamos una
        // caja gigante para toda la barda: bloquearia el centro del mapa.
        const auto& aabb = barda.getAAbb();
        float minX = aabb.mins.x * 0.92f;
        float maxX = aabb.maxs.x * 0.92f;
        float minZ = aabb.mins.z * 0.92f;
        float maxZ = aabb.maxs.z * 0.92f;
        const float ancho = maxX - minX;
        const float largo = maxZ - minZ;
        // Si una version del OBJ tiene un AABB mal importado, evitar
        // encerrar accidentalmente todo el mapa con cajas invalidas.
        if (!std::isfinite(ancho) || !std::isfinite(largo) ||
            ancho < 120.0f || largo < 120.0f ||
            ancho > 320.0f || largo > 320.0f) {
            minX = minZ = -135.0f;
            maxX = maxZ = 135.0f;
            std::cerr << "[Colisiones] AABB de barda fuera de rango; "
                         "se usan limites aproximados +/-135.\n";
        }
        const float xMedio = (minX + maxX) * 0.5f;
        const float zMedio = (minZ + maxZ) * 0.5f;
        const float e = ESPESOR_COLISION_BARDA * 0.5f;
        obstaculosEscenario.push_back({"Barda norte",
           cajaMuro(xMedio, minZ, (maxX - minX) * 0.5f + e, e), false});
        obstaculosEscenario.push_back({"Barda sur",
           cajaMuro(xMedio, maxZ, (maxX - minX) * 0.5f + e, e), false});
        obstaculosEscenario.push_back({"Barda oeste",
           cajaMuro(minX, zMedio, e, (maxZ - minZ) * 0.5f + e), false});
        obstaculosEscenario.push_back({"Barda este",
           cajaMuro(maxX, zMedio, e, (maxZ - minZ) * 0.5f + e), false});
        std::cout << "[Colisiones] Barda X [" << minX << ", " << maxX
                  << "] Z [" << minZ << ", " << maxZ << "]\n";
    }
    for (size_t i = 0; i < decoraciones.size(); ++i) {
        const auto& sepultura = decoraciones[i];
        if (!decoracionCargada[sepultura.modelo]) continue;
        obstaculosEscenario.push_back({"Sepultura " + std::to_string(i + 1),
                                      crearCajaSepultura(sepultura), true});
    }
    std::cout << "[Colisiones] " << obstaculosEscenario.size()
              << " OBB para barda y tumbas. Pulsa C para visualizarlas.\n";
}

// Reutilizamos testSphereOBox() de Headers/Colisiones.h, como en clase.
// El collider de la momia es una esfera SBB; todas las cajas se calculan
// una vez. Usamos plano XZ para bloquear las bases incluso sobre lomas.
float radioMomiaActual() {
    return std::max(1.0f, RADIO_COLISION_MOMIA_BASE *
                           escalaMomia / std::max(escalaMomiaInicial, 0.00001f));
}

bool colisionaConEscenario(const glm::vec2& posicion, float radio,
                          std::string* obstaculoEncontrado) {
    const AbstractModel::SBB cuerpo(glm::vec3(posicion.x, 0.0f, posicion.y), radio);
    // Impedir salir de la extension del terreno aunque falte el OBJ de barda.
    const float limite = TAMANO_TERRENO * 0.5f - radio;
    if (std::abs(posicion.x) > limite || std::abs(posicion.y) > limite) {
        if (obstaculoEncontrado) *obstaculoEncontrado = "Limite del terreno";
        return true;
    }
    for (const auto& obstaculo : obstaculosEscenario) {
        // G oculta temporalmente las lapidas; tambien desactiva sus colisiones.
        if (obstaculo.esSepultura && !mostrarLapidas) continue;
        if (testSphereOBox(cuerpo, obstaculo.caja)) {
            if (obstaculoEncontrado) *obstaculoEncontrado = obstaculo.nombre;
            return true;
        }
    }
    return false;
}

// Carga de prueba: cada FBX puede contener geometria y un clip de Mixamo.
// No se utiliza el OBJ estatico ni el Revolver.fbx en esta fase: el arma
// requiere comprobar si ya esta integrada al rig o necesita sujetarse a un hueso.
// Inspeccion real de los 4 FBX:
//   Idle no contiene MALLAS, solo animaciones (NO puede dibujarse).
//   Walk contiene cuerpo y arma con cuatro AnimStacks; el par 0/1 es el
//   movimiento anterior (reposo) y 2/3 la caminata exportada en Mixamo/Blender.
//   Shooting tiene cinco animaciones; la ultima es el disparo.
//   Death tiene una malla y una animacion. Su escala de nodo es 1.
// Para evitar que desaparezca el protagonista, la malla BASE siempre sera Walk.
void cargarMariachi() {
    // No se llama loadModel para el archivo Idle: no tiene geometria.
    // Las pistas que necesitamos para la prueba de reposo estan en el FBX Walk.
    mariachiClipsCargados[0] = false;
    for (size_t i : {size_t(1), size_t(2), size_t(3)}) {
        std::ifstream archivo(RUTAS_MARIACHI[i], std::ios::binary);
        if (!archivo.good()) {
            std::cerr << "[Mariachi] FBX no encontrado: " << RUTAS_MARIACHI[i] << '\n';
            continue;
        }
        archivo.close();
        modelosMariachi[i].loadModel(RUTAS_MARIACHI[i]);
        modelosMariachi[i].setShader(&shaderIluminacion);
        modelosMariachi[i].setAnimationIndex(0);
        mariachiClipsCargados[i] = !modelosMariachi[i].getMeshes().empty();
        if (mariachiClipsCargados[i])
            std::cout << "[Mariachi] Malla + animaciones importadas: "
                      << NOMBRES_ANIMACIONES_MARIACHI[i] << '\n';
        else
            std::cerr << "[Mariachi] No se importo la malla: " << RUTAS_MARIACHI[i] << '\n';
    }
    // IMPORTANTISIMO: no desactivar la camara por faltar la malla del Idle.
    mariachiCargado = mariachiClipsCargados[1];
    if (!mariachiCargado) {
        std::cerr << "[Mariachi] ERROR: falta la malla de Pistol Walk.\n";
        return;
    }
    // No calcular altura desde getAAbb(): incluye la malla del revolver, con
    // coordenadas locales mayores que las de la geometria del cuerpo.
    // La altura corporal medible del FBX es 0.999512 * escala nodo 102.725.
    escalaMariachi = ALTURA_OBJETIVO_MARIACHI /
                     (ALTURA_MALLA_LOCAL_MARIACHI * ESCALA_NODO_MARIACHI_WALK);
    escalaMariachiInicial = escalaMariachi;
    // Referencia: momia = 22 unidades; mariachi = 21 (altura similar).
    std::cout << "[Mariachi] FBX Idle sin malla: usando Pistol Walk (cuerpo+arma).\n"
              << "[Mariachi] Altura objetivo: " << ALTURA_OBJETIVO_MARIACHI
              << " | Escala OpenGL: " << escalaMariachi << '\n'
              << "[Mariachi] Camara tercera persona activada. Rueda = zoom; F = libre.\n";
}

bool posicionMariachiTocaMomias(const glm::vec2& posicion) {
    if (!momiaCargada || !mostrarMomias) return false;
    AbstractModel::SBB jugador(glm::vec3(posicion.x, 0.0f, posicion.y),
                              RADIO_COLISION_MARIACHI);
    for (const auto& momia : estadosMomias) {
        if (!momia.inicializada || momia.fase == FaseMomia::Morir) continue;
        AbstractModel::SBB enemigo(glm::vec3(momia.posicion.x, 0.0f, momia.posicion.y),
                                  radioMomiaActual());
        if (testSphereSphereIntersection(jugador, enemigo)) return true;
    }
    return false;
}

// Movimiento del jugador en XZ relativo a la camara de seguimiento.
// Avance separado en X y Z para permitir deslizarse junto a una tumba/muro.
void actualizarMariachi(float dt) {
    if (!mariachiCargado || dt <= 0.0f) return;
    if (mariachi.muerto) {
        mariachi.segundosMuerte += dt;
        mariachi.animacion = AnimacionMariachi::Death;
        return;
    }
    mariachi.segundosDisparo = std::max(0.0f, mariachi.segundosDisparo - dt);
    if ((glfwGetKey(ventana, GLFW_KEY_SPACE) == GLFW_PRESS ||
         mandoXbox.gatilloDerecho) &&
        mariachiClipsCargados[static_cast<int>(AnimacionMariachi::Shoot)] &&
        mariachi.segundosDisparo <= 0.0f)
        mariachi.segundosDisparo = TIEMPO_DISPARO_PRUEBA;

    glm::vec2 movimiento(0.0f);
    if (glfwGetKey(ventana, GLFW_KEY_W) == GLFW_PRESS) movimiento += glm::vec2(-std::sin(anguloCamaraJuego), -std::cos(anguloCamaraJuego));
    if (glfwGetKey(ventana, GLFW_KEY_S) == GLFW_PRESS) movimiento -= glm::vec2(-std::sin(anguloCamaraJuego), -std::cos(anguloCamaraJuego));
    if (glfwGetKey(ventana, GLFW_KEY_D) == GLFW_PRESS) movimiento += glm::vec2(std::cos(anguloCamaraJuego), -std::sin(anguloCamaraJuego));
    if (glfwGetKey(ventana, GLFW_KEY_A) == GLFW_PRESS) movimiento -= glm::vec2(std::cos(anguloCamaraJuego), -std::sin(anguloCamaraJuego));
    if (mandoXbox.disponible) {
        // GLFW: stick Y es negativo hacia adelante, positivo hacia atras.
        const glm::vec2 frente(-std::sin(anguloCamaraJuego), -std::cos(anguloCamaraJuego));
        const glm::vec2 derecha(std::cos(anguloCamaraJuego), -std::sin(anguloCamaraJuego));
        movimiento += derecha * mandoXbox.stickIzquierdo.x -
                      frente * mandoXbox.stickIzquierdo.y;
    }
    // Intensidad analogica: media inclinacion = media rapidez.
    // Limite a 1 para teclado+stick o movimiento diagonal.
    const float magnitudMovimiento = glm::length(movimiento);
    const float intensidad = glm::min(magnitudMovimiento, 1.0f);
    const bool caminando = intensidad > 0.001f;
    if (caminando) {
        const glm::vec2 dir = movimiento / magnitudMovimiento;
        const glm::vec2 paso = dir * (VELOCIDAD_MARIACHI * intensidad * dt);
        glm::vec2 posible = mariachi.posicion + paso;
        if (!colisionaConEscenario(posible, RADIO_COLISION_MARIACHI) &&
            !posicionMariachiTocaMomias(posible)) {
            mariachi.posicion = posible;
        } else {
            // Si choca diagonalmente, probar cada componente por separado.
            posible = mariachi.posicion + glm::vec2(paso.x, 0.0f);
            if (!colisionaConEscenario(posible, RADIO_COLISION_MARIACHI) &&
                !posicionMariachiTocaMomias(posible)) mariachi.posicion = posible;
            posible = mariachi.posicion + glm::vec2(0.0f, paso.y);
            if (!colisionaConEscenario(posible, RADIO_COLISION_MARIACHI) &&
                !posicionMariachiTocaMomias(posible)) mariachi.posicion = posible;
        }
        mariachi.giroY = glm::degrees(std::atan2(dir.x, dir.y)) +
                         CORRECCION_ORIENTACION_MARIACHI;
    }
    if (mariachi.segundosDisparo > 0.0f && mariachiClipsCargados[2])
        mariachi.animacion = AnimacionMariachi::Shoot;
    else if (caminando && mariachiClipsCargados[1])
        mariachi.animacion = AnimacionMariachi::Walk;
    else
        mariachi.animacion = AnimacionMariachi::Idle;
}

void dibujarMariachi() {
    if (!mariachiCargado || !mostrarMariachi) return;

    // Si esta quieto o camina se dibuja la misma geometria/skin:
    // FBX Walk es el UNICO modelo con malla disponible para ambos estados.
    // Cambiar solo el indice de animacion evita que el personaje desaparezca.
    int clip = 1;  // Modelo con malla corporal y arma.
    int animacion = 0;  // Pistas de reposo exportadas dentro de Walk.
    if (mariachi.animacion == AnimacionMariachi::Walk) animacion = 2;
    else if (mariachi.animacion == AnimacionMariachi::Shoot && mariachiClipsCargados[2]) {
        clip = 2;
        animacion = 4;
    } else if (mariachi.animacion == AnimacionMariachi::Death && mariachiClipsCargados[3]) {
        clip = 3;
        animacion = 0;
    }
    modelosMariachi[clip].setAnimationIndex(animacion);

    // Carga y dibuja la misma altura visual incluso si un clip procede de
    // otro FBX con una escala de nodo distinta (incluido Death, nodo 1).
    float escalaDelClip = escalaMariachi;
    if (clip == 2)
        escalaDelClip *= ESCALA_NODO_MARIACHI_WALK / ESCALA_NODO_MARIACHI_SHOOT;
    else if (clip == 3)
        escalaDelClip *= ESCALA_NODO_MARIACHI_WALK / ESCALA_NODO_MARIACHI_DEATH;

    const float altura = terreno.getHeightTerrain(mariachi.posicion.x, mariachi.posicion.y);
    glm::mat4 matriz(1.0f);
    matriz = glm::translate(matriz, glm::vec3(mariachi.posicion.x, altura, mariachi.posicion.y));
    matriz = glm::rotate(matriz,
                glm::radians(mariachi.giroY + ajusteOrientacionMariachi),
                glm::vec3(0.0f, 1.0f, 0.0f));
    matriz = glm::scale(matriz, glm::vec3(escalaDelClip));
    shaderIluminacion.setInt("usarBlendmap", 0);
    shaderIluminacion.setInt("texture1", 0);
    shaderIluminacion.setVectorFloat2("scaleUV", 0.0f, 0.0f);
    glActiveTexture(GL_TEXTURE0);
    glDisable(GL_CULL_FACE);
    if (mariachi.animacion == AnimacionMariachi::Death && mariachiClipsCargados[3])
        modelosMariachi[clip].renderAtTime(matriz, std::min(mariachi.segundosMuerte,
                                             DURACION_MUERTE_MARIACHI - 0.06f));
    else
        modelosMariachi[clip].render(matriz);
    glEnable(GL_CULL_FACE);
}

glm::mat4 calcularVistaActual() {
    if (!camaraSeguimiento || !mariachiCargado) {
        posicionCamaraDibujo = camara->getPosition();
        return camara->getViewMatrix();
    }
    const float h = terreno.getHeightTerrain(mariachi.posicion.x, mariachi.posicion.y);
    // Enfocar el torso del personaje, no su posicion (pies) sobre el suelo.
    // A esta distancia y con FOV=45 el cuerpo de 21 unidades cabe completo.
    const glm::vec3 objetivo(mariachi.posicion.x, h + ALTURA_OBJETIVO_MARIACHI * 0.54f,
                             mariachi.posicion.y);
    const float distanciaHorizontal = distanciaCamaraJuego * std::cos(inclinacionCamaraJuego);
    posicionCamaraDibujo = objetivo + glm::vec3(
        std::sin(anguloCamaraJuego) * distanciaHorizontal,
        std::sin(inclinacionCamaraJuego) * distanciaCamaraJuego,
        std::cos(anguloCamaraJuego) * distanciaHorizontal);
    return glm::lookAt(posicionCamaraDibujo, objetivo, glm::vec3(0.0f, 1.0f, 0.0f));
}

// Inicializar patrullas originales, ahora usadas como puntos de aparicion.
void inicializarEstadosMomias() {
    for (size_t i = 0; i < patrullasMomias.size(); ++i) {
        const auto& patrulla = patrullasMomias[i];
        auto& estado = estadosMomias[i];
        const glm::vec2 trayecto = patrulla.fin - patrulla.inicio;
        const float longitud = glm::length(trayecto);
        if (longitud < 0.001f) continue;
        const glm::vec2 dir = trayecto / longitud;
        const float t = std::fmod(patrulla.desfase, longitud * 2.0f);
        estado.haciaFin = t <= longitud;
        estado.posicion = patrulla.inicio + dir *
                         (estado.haciaFin ? t : (2.0f * longitud - t));
        if (colisionaConEscenario(estado.posicion, radioMomiaActual())) {
            for (int paso = 0; paso <= 30; ++paso) {
                const glm::vec2 candidato = patrulla.inicio +
                                        dir * (longitud * paso / 30.0f);
                if (!colisionaConEscenario(candidato, radioMomiaActual())) {
                    estado.posicion = candidato;
                    break;
                }
            }
        }
        const glm::vec2 mirada = estado.haciaFin ? dir : -dir;
        estado.giroY = glm::degrees(std::atan2(mirada.x, mirada.y)) +
                       CORRECCION_ORIENTACION_MOMIA;
        estado.inicializada = true;
        estado.obstaculoAnterior = false;
        cambiarFaseMomia(estado, animacionExtraDisponible[0] ?
                         FaseMomia::Levantarse : FaseMomia::Perseguir);
        // Aparicion escalonada para que no comiencen totalmente sincronizadas.
        estado.tiempoFase = -(0.38f * static_cast<float>(i));
    }
}

// Cada momia tiene su tiempo de clip independiente y comparte las mallas
// cargadas de cada animacion. No se mezclan modelos con esqueletos distintos.
void actualizarMomias(float dt) {
    if (!momiaCargada || !mostrarMomias || dt <= 0.0f) return;
    for (size_t i = 0; i < estadosMomias.size(); ++i) {
        auto& estado = estadosMomias[i];
        if (!estado.inicializada) continue;
        estado.tiempoFase += dt;
        if (estado.tiempoFase < 0.0f) continue;
        if (estado.fase == FaseMomia::Morir) continue;
        if (estado.fase == FaseMomia::Levantarse) {
            if (estado.tiempoFase >= DURACION_STAND_UP - 0.04f)
                cambiarFaseMomia(estado, FaseMomia::Perseguir);
            continue;
        }
        if (estado.fase == FaseMomia::Reaccionar) {
            if (estado.tiempoFase >= DURACION_HIT - 0.04f)
                cambiarFaseMomia(estado, FaseMomia::Perseguir);
            continue;
        }
        if (!mariachiCargado || mariachi.muerto) continue;
        glm::vec2 rumbo = mariachi.posicion - estado.posicion;
        float distancia = glm::length(rumbo);
        if (distancia < 0.001f) continue;
        const glm::vec2 direccion = rumbo / distancia;
        // Mismo eje Y que usamos al orientar la momia en la version Walking.
        estado.giroY = glm::degrees(std::atan2(direccion.x, direccion.y)) +
                       CORRECCION_ORIENTACION_MOMIA;

        if (estado.fase == FaseMomia::Atacar) {
            // Un solo golpe por ciclo; no danar cada fotograma.
            if (!estado.golpeRegistrado &&
                estado.tiempoFase >= DURACION_PUNCH * 0.48f) {
                estado.golpeRegistrado = true;
                if (distancia <= RANGO_GOLPE_MOMIA) {
                    mariachi.vida = std::max(0, mariachi.vida - DANO_PUNETAZO);
                    std::cout << "[Combate] Momia " << i + 1
                              << " golpeo al mariachi. Vida restante: "
                              << mariachi.vida << "/100\n";
                    const std::string titulo = "Serenata de Ultratumba - Vida: " +
                                               std::to_string(mariachi.vida) + "/100";
                    glfwSetWindowTitle(ventana, titulo.c_str());
                    if (mariachi.vida == 0) {
                        mariachi.muerto = true;
                        mariachi.segundosMuerte = 0.0f;
                        mariachi.animacion = AnimacionMariachi::Death;
                        std::cout << "[Combate] Mariachi derrotado. Pulsa R para reiniciar.\n";
                    }
                }
            }
            if (estado.tiempoFase >= DURACION_PUNCH - 0.05f) {
                cambiarFaseMomia(estado,
                    distancia <= RANGO_ATAQUE_MOMIA && !mariachi.muerto
                    ? FaseMomia::Atacar : FaseMomia::Perseguir);
            }
            continue;
        }

        if (distancia <= RANGO_ATAQUE_MOMIA && animacionExtraDisponible[1]) {
            cambiarFaseMomia(estado, FaseMomia::Atacar);
            continue;
        }
        if (distancia >= RANGO_DETECCION_MOMIA) continue;

        const float paso = std::min(VELOCIDAD_PERSECUCION_MOMIA * dt,
                                    std::max(0.0f, distancia -
                                      (radioMomiaActual() + RADIO_COLISION_MARIACHI + 0.25f)));
        if (paso <= 0.001f) continue;

        // No atravesar barda, tumbas, mariachi ni otras momias.
        auto lugarLibre = [&](const glm::vec2& candidato) -> bool {
            if (colisionaConEscenario(candidato, radioMomiaActual())) return false;
            const float separacionJugador = radioMomiaActual() + RADIO_COLISION_MARIACHI;
            if (glm::distance(candidato, mariachi.posicion) < separacionJugador) return false;
            for (size_t j = 0; j < estadosMomias.size(); ++j) {
                if (i == j || !estadosMomias[j].inicializada ||
                    estadosMomias[j].fase == FaseMomia::Morir) continue;
                if (glm::distance(candidato, estadosMomias[j].posicion) <
                    radioMomiaActual() * 1.75f) return false;
            }
            return true;
        };
        const glm::vec2 candidato = estado.posicion + direccion * paso;
        if (lugarLibre(candidato)) {
            estado.posicion = candidato;
            estado.obstaculoAnterior = false;
            continue;
        }

        // Deslizamiento sobre un costado del obstaculo: primero componentes
        // de X/Z y luego direcciones desviadas, sin atravesar colisionadores.
        glm::vec2 mejor = estado.posicion;
        float mejorDistancia = distancia;
        const std::array<glm::vec2, 8> alternativas = {{
            glm::vec2(direccion.x, 0.0f), glm::vec2(0.0f, direccion.y),
            glm::vec2(-direccion.y, direccion.x),
            glm::vec2(direccion.y, -direccion.x),
            glm::vec2(direccion.x - direccion.y, direccion.y + direccion.x),
            glm::vec2(direccion.x + direccion.y, direccion.y - direccion.x),
            glm::vec2(0.5f * direccion.x - direccion.y,
                      0.5f * direccion.y + direccion.x),
            glm::vec2(0.5f * direccion.x + direccion.y,
                      0.5f * direccion.y - direccion.x)
        }};
        for (const auto& desviacion : alternativas) {
            const float largo = glm::length(desviacion);
            if (largo < 0.001f) continue;
            const glm::vec2 prueba = estado.posicion + (desviacion / largo) * paso;
            const float distanciaNueva = glm::distance(prueba, mariachi.posicion);
            if (lugarLibre(prueba) && distanciaNueva < mejorDistancia - 0.001f) {
                mejorDistancia = distanciaNueva;
                mejor = prueba;
            }
        }
        if (mejorDistancia < distancia) {
            estado.posicion = mejor;
            estado.obstaculoAnterior = false;
        } else {
            // Si queda atrapada en una esquina, no se teletransporta.
            estado.obstaculoAnterior = true;
        }
    }
}

// Selecciona el FBX correcto y reinicia su reloj cuando cambia de estado.
// renderAtTime impide que StandUp/Attack/Death arranquen a mitad del clip.
void dibujarMomias() {
    if (!momiaCargada || !mostrarMomias) return;
    shaderIluminacion.setInt("usarBlendmap", 0);
    shaderIluminacion.setInt("texture1", 0);
    shaderIluminacion.setVectorFloat2("scaleUV", 0.0f, 0.0f);
    glActiveTexture(GL_TEXTURE0);
    glDisable(GL_CULL_FACE);
    for (const auto& estado : estadosMomias) {
        if (!estado.inicializada) continue;
        Model* modelo = &modeloMomia;
        float segundos = std::max(0.0f, estado.tiempoFase);
        switch (estado.fase) {
          case FaseMomia::Levantarse:
            if (animacionExtraDisponible[0]) {
                modelo = &animacionesExtraMomia[0];
                segundos = std::min(segundos, DURACION_STAND_UP - 0.06f);
            }
            break;
          case FaseMomia::Atacar:
            if (animacionExtraDisponible[1]) {
                modelo = &animacionesExtraMomia[1];
                segundos = std::min(segundos, DURACION_PUNCH - 0.06f);
            }
            break;
          case FaseMomia::Reaccionar:
            if (animacionExtraDisponible[2]) {
                modelo = &animacionesExtraMomia[2];
                segundos = std::min(segundos, DURACION_HIT - 0.06f);
            }
            break;
          case FaseMomia::Morir:
            if (animacionExtraDisponible[3]) {
                modelo = &animacionesExtraMomia[3];
                segundos = std::min(segundos, DURACION_DYING - 0.06f);
            }
            break;
          case FaseMomia::Perseguir:
            segundos = std::fmod(segundos, DURACION_WALK - 0.03f);
            break;
        }
        const float altura = terreno.getHeightTerrain(estado.posicion.x, estado.posicion.y);
        glm::mat4 matriz(1.0f);
        matriz = glm::translate(matriz,
                  glm::vec3(estado.posicion.x, altura, estado.posicion.y));
        matriz = glm::rotate(matriz, glm::radians(estado.giroY), glm::vec3(0, 1, 0));
        matriz = glm::scale(matriz, glm::vec3(escalaMomia));
        matriz = glm::translate(matriz, -apoyoMomia);
        modelo->renderAtTime(matriz, segundos);
    }
    glEnable(GL_CULL_FACE);
}

// Reproduce el modo wireframe de la practica para ver SBB y OBB.
void dibujarColisionadores(const glm::mat4& vista, const glm::mat4& proyeccion) {
    if (!mostrarColisionadores) return;
    shaderColision.setMatrix4("view", 1, GL_FALSE, glm::value_ptr(vista));
    shaderColision.setMatrix4("projection", 1, GL_FALSE, glm::value_ptr(proyeccion));
    glDisable(GL_CULL_FACE);
    for (const auto& obstaculo : obstaculosEscenario) {
        if (obstaculo.esSepultura && !mostrarLapidas) continue;
        const auto& caja = obstaculo.caja;
        // Las cajas de colision se proyectan en XZ; para visualizarlas
        // dibujamos una seccion de 5 unidades de altura sobre el terreno.
        glm::mat4 matriz(1.0f);
        const float h = terreno.getHeightTerrain(caja.c.x, caja.c.z);
        matriz = glm::translate(matriz, glm::vec3(caja.c.x, h + 2.5f, caja.c.z));
        matriz *= glm::mat4_cast(caja.u);
        matriz = glm::scale(matriz, glm::vec3(caja.e.x * 2.0f, 5.0f, caja.e.z * 2.0f));
        cajaColision.enableWireMode();
        cajaColision.render(matriz);
    }
    if (mostrarMomias) for (const auto& estado : estadosMomias) {
        if (!estado.inicializada || estado.fase == FaseMomia::Morir) continue;
        const float radio = radioMomiaActual();
        glm::mat4 matriz(1.0f);
        const float h = terreno.getHeightTerrain(estado.posicion.x, estado.posicion.y);
        matriz = glm::translate(matriz,
                    glm::vec3(estado.posicion.x, h + radio, estado.posicion.y));
        matriz = glm::scale(matriz, glm::vec3(radio * 2.0f));
        esferaColision.enableWireMode();
        esferaColision.render(matriz);
    }
    if (mariachiCargado && mostrarMariachi) {
        glm::mat4 matriz(1.0f);
        const float h = terreno.getHeightTerrain(mariachi.posicion.x, mariachi.posicion.y);
        matriz = glm::translate(matriz,
                   glm::vec3(mariachi.posicion.x, h + RADIO_COLISION_MARIACHI, mariachi.posicion.y));
        matriz = glm::scale(matriz, glm::vec3(RADIO_COLISION_MARIACHI * 2.0f));
        esferaColision.enableWireMode();
        esferaColision.render(matriz);
    }
    glEnable(GL_CULL_FACE);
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
        const glm::vec3 posicionCamara = posicionCamaraDibujo;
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
    const glm::mat4 vista = calcularVistaActual();

    shaderIluminacion.setMatrix4("projection", 1, GL_FALSE, glm::value_ptr(proyeccion));
    shaderIluminacion.setMatrix4("view", 1, GL_FALSE, glm::value_ptr(vista));
    shaderSkybox.setMatrix4("projection", 1, GL_FALSE, glm::value_ptr(proyeccion));
    shaderSkybox.setMatrix4("view", 1, GL_FALSE,
                            glm::value_ptr(glm::mat4(glm::mat3(vista))));

    configurarIluminacion();
    dibujarTerreno();
    dibujarBarda();
    dibujarMomias();
    dibujarMariachi();
    dibujarDecoracion();
    dibujarColisionadores(vista, proyeccion);
    dibujarSkybox();
}

void liberarRecursos() {
    if (!ventana) return;
    if (bardaCargada) barda.destroy();
    if (momiaCargada) modeloMomia.destroy();
    for (size_t i = 0; i < animacionesExtraMomia.size(); ++i)
        if (animacionExtraDisponible[i]) animacionesExtraMomia[i].destroy();
    for (size_t i = 0; i < modelosMariachi.size(); ++i)
        if (mariachiClipsCargados[i]) modelosMariachi[i].destroy();
    for (size_t i = 0; i < modelosDecoracion.size(); ++i) {
        if (decoracionCargada[i]) modelosDecoracion[i].destroy();
    }
    terreno.destroy();
    esferaSkybox.destroy();
    cajaColision.destroy();
    esferaColision.destroy();
    shaderColision.destroy();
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
        leerMandoXbox();  // Detecta incluso si se conecta despues de iniciar.
        if (glfwGetMouseButton(ventana, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS &&
            camaraSeguimiento && mariachiCargado) {
            anguloCamaraJuego += desplazamientoX * 0.006f;
            inclinacionCamaraJuego = glm::clamp(
                inclinacionCamaraJuego - desplazamientoY * 0.003f,
                glm::radians(-10.0f), glm::radians(65.0f));
        }
        if (camaraSeguimiento && mariachiCargado && mandoXbox.disponible) {
            // Camara en tercera persona, independiente del stick izquierdo.
            // Movimiento suave e independiente de la cantidad de FPS.
            anguloCamaraJuego += mandoXbox.stickDerecho.x *
                                 SENSIBILIDAD_CAMARA_XBOX_X * deltaTime;
            inclinacionCamaraJuego = glm::clamp(
                inclinacionCamaraJuego - mandoXbox.stickDerecho.y *
                                         SENSIBILIDAD_CAMARA_XBOX_Y * deltaTime,
                glm::radians(-10.0f), glm::radians(65.0f));
            // Botones LB/RB: zoom suave opcional.
            const float zoom = (mandoXbox.botonRB ? 1.0f : 0.0f) -
                               (mandoXbox.botonLB ? 1.0f : 0.0f);
            distanciaCamaraJuego = glm::clamp(
                distanciaCamaraJuego + zoom * ZOOM_MANDO_POR_SEGUNDO * deltaTime,
                24.0f, 75.0f);
        }
        if (camaraSeguimiento && mariachiCargado) {
            actualizarMariachi(deltaTime);
        } else {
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
        // Si la camara esta libre, W/A/S/D la desplazan; el personaje se queda quieto.
        } 
        desplazamientoX = 0.0f;
        desplazamientoY = 0.0f;

        actualizarMomias(deltaTime);
        TimeManager::Instance().CalculateFrameRate(false);
        dibujarEscena();
        glfwSwapBuffers(ventana);
    }
    liberarRecursos();
    return 0;
}
