// Serenata de Ultratumba - Menu principal, pausa, victoria y derrota con mando Xbox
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
#include <sstream>
#include <cstdlib>
#include <chrono>
#include <thread>
#include <cstring>
#include <AL/al.h>
#include <AL/alc.h>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#define GLM_FORCE_RADIANS
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/constants.hpp>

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
// Efectos permanentes de ambientacion: niebla de distancia y sombras direccionales.
// No se pueden desactivar durante el juego.
constexpr int RESOLUCION_SOMBRAS = 2048;
// Bruma de suelo tenue: aparece a media distancia y se disipa
// gradualmente antes de llegar a la cintura del personaje.
// Las alturas se miden en unidades del mundo (suelo mayormente Y=0..5).
constexpr float NIEBLA_INICIO = 15.0f;
constexpr float NIEBLA_FIN = 100.0f;
constexpr float NIEBLA_INTENSIDAD = 0.58f;
constexpr float NIEBLA_ALTURA_BASE = 2.0f;
constexpr float NIEBLA_ALTURA_TOPE = 10.0f;
// La bruma conserva su altura/densidad; solo toma una tonalidad mas fria.
const glm::vec3 COLOR_BRUMA(0.16f, 0.19f, 0.25f);
// Luna direccional permanente + cuatro luces puntuales calidas de velas.
// No se generan mapas de sombras adicionales para las velas: mantenemos el
// shadow mapping lunar tal como estaba, sin cuatro pases extra por frame.
const glm::vec3 DIRECCION_LUZ_LUNAR = glm::normalize(glm::vec3(-0.72f, -0.64f, -0.38f));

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
// Vela del usuario: un unico OBJ/MTL importado una vez y renderizado cuatro veces.
const char* RUTA_VELA = "../models/Vela/vela.obj";
constexpr float ESCALA_VELA = 0.38f; // Altura visual ~4.56 unidades (mariachi ~21).
// Centro horizontal y base reales calculados del OBJ original de Blender.
const glm::vec3 APOYO_VELA(-0.1503195f, -0.571807f, 0.066355f);
constexpr float ALTURA_FLAMA_LOCAL_VELA = 9.5f; // Centro aproximado de la llama OBJ.

// Emisor de proyectiles: OBJ, MTL y textura original en models/Mariachi/.
// Cada particula utiliza el mismo OBJ de bala.
// La malla se carga una sola vez; cada proyectil tiene posicion, velocidad
// y tiempo de vida. No se agregan humo ni efectos especiales.
const char* RUTA_BALA = "../models/Mariachi/bala.obj";
constexpr float VELOCIDAD_BALA = 90.0f;
constexpr float VIDA_BALA_SEGUNDOS = 1.5f;
constexpr float LONGITUD_VISUAL_BALA = 0.8f; // Bala mas pequena que el revolver
constexpr float RADIO_IMPACTO_BALA = 0.35f;
constexpr int VIDA_INICIAL_MOMIA = 3;
constexpr int DANO_BALA = 1;
constexpr size_t MAX_BALAS = 48;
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
// Tres rondas sin cargar FBX adicionales: todos reutilizan las mallas/rig.
constexpr std::array<int, 3> MOMIAS_POR_OLEADA = {{3, 5, 7}};
constexpr float PAUSA_ENTRE_OLEADAS = DURACION_DYING + 1.3f;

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
// Camara mas cercana al personaje y retraccion al encontrar obstaculos.
// Camara TPS tipo sobre-el-hombro, mas cercana al mariachi.
constexpr float DISTANCIA_CAMARA_JUEGO = 21.0f;
constexpr float DISTANCIA_CAMARA_MIN = 10.0f;
constexpr float DISTANCIA_CAMARA_MAX = 47.0f;
constexpr float DESPLAZAMIENTO_HOMBRO = 3.5f;
constexpr float DISTANCIA_MIRADA_ADELANTE = 12.0f;
// Apuntado con LT: camera mas proxima al hombro derecho, sin perder la vista TPS.
constexpr float DISTANCIA_CAMARA_APUNTAR = 14.0f;
constexpr float DESPLAZAMIENTO_HOMBRO_APUNTAR = 5.4f;
constexpr float DISTANCIA_MIRADA_APUNTAR = 32.0f;
constexpr float CAMPO_VISION_NORMAL = 45.0f;
constexpr float CAMPO_VISION_APUNTAR = 38.0f;
constexpr float VELOCIDAD_TRANSICION_APUNTADO = 12.0f;
constexpr float RADIO_CAMARA_COLISION = 0.9f;  // Evita situar el ojo pegado a un muro.
constexpr float MARGEN_CAMARA_OBSTACULO = 1.25f;
// Mando Xbox: mapeo estandar de GLFW 3.3 (gamepad/XInput en Windows).
// Stick izquierdo = mover, derecho = camara; LT = apuntar; RT = disparar.
constexpr float ZONA_MUERTA_STICK = 0.19f;
constexpr float SENSIBILIDAD_CAMARA_XBOX_X = 2.7f;  // radianes/segundo
constexpr float SENSIBILIDAD_CAMARA_XBOX_Y = 1.8f;
constexpr float UMBRAL_GATILLO_DISPARO = 0.45f;
constexpr float UMBRAL_GATILLO_APUNTAR = 0.45f;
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
// Contador visual de rendimiento: actualizacion cada segundo, sin parpadeo.
int fpsMostrados = -1;

// Una sola lectura del mando por frame. No modifica ni sustituye teclado/raton.
struct EntradaXbox {
    bool disponible = false;
    int joystick = -1;
    glm::vec2 stickIzquierdo = glm::vec2(0.0f);  // X derecha, Y abajo
    glm::vec2 stickDerecho = glm::vec2(0.0f);    // X derecha, Y abajo
    bool gatilloDerecho = false;
    bool gatilloIzquierdo = false; // LT: apuntado (mantener presionado).
    bool botonVer = false;         // View/Back, para mostrar colisionadores
    bool botonInicio = false;      // Start/Menu, pausa y continuar
    bool botonA = false;           // Confirmar seleccion
    bool botonB = false;           // Cancelar pausa
    bool crucetaArriba = false;
    bool crucetaAbajo = false;
    bool botonLB = false;          // Zoom cercano
    bool botonRB = false;          // Zoom lejano
};
EntradaXbox mandoXbox;
int ultimoMandoDetectado = -2;  // -2: aun no se comprobo
bool botonVerAnterior = false;
bool botonInicioAnterior = false;
bool botonAAnterior = false;
bool botonBAnterior = false;
int direccionMenuAnterior = 0;
bool mostrarLecturasMando = false;  // F8: diagnostico opcional de ejes.
double proximoRegistroMando = 0.0;

Shader shaderSkybox;
Shader shaderIluminacion;
Shader shaderColision; // Dibuja colisionadores al pulsar C.
Shader shaderProfundidad;  // Pase de profundidad desde la luz (shadow mapping).
GLuint framebufferSombras = 0;
GLuint texturaProfundidadSombras = 0;
bool sombrasDisponibles = false; // Unicamente refleja si la GPU preparo el framebuffer.
glm::mat4 matrizLuz(1.0f);

Box cajaColision;
Sphere esferaColision(12, 12);
bool mostrarColisionadores = false;
std::shared_ptr<FirstPersonCamera> camara(new FirstPersonCamera());

Sphere esferaSkybox(20, 20);
Terrain terreno(-1, -1, TAMANO_TERRENO, 32.0f,
                "../Textures/heightmap_cementerio_alineado_blendmap.png");
Model barda;
bool bardaCargada = false;
Model modeloVela;
bool velaCargada = false;
Model modeloBala;
bool balaCargada = false;
// Datos en coordenadas OBJ reales: X es el eje longitudinal de la bala.
const glm::vec3 CENTRO_OBJ_BALA(-0.330265f, 0.774695f, 0.054918f);
constexpr float LONGITUD_OBJ_BALA = 0.01511f;
const float ESCALA_MODELO_BALA = LONGITUD_VISUAL_BALA / LONGITUD_OBJ_BALA;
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

struct ParticulaBala {
    glm::vec3 posicion = glm::vec3(0.0f);
    glm::vec3 velocidad = glm::vec3(0.0f);
    float tiempoVida = 0.0f;
    bool activa = false;
};
// Reserva fija: no hay asignaciones de memoria durante un disparo.
std::array<ParticulaBala, MAX_BALAS> balas;
// Inicialmente seguimiento al personaje. F alterna con camara libre.
bool camaraSeguimiento = true;
float anguloCamaraJuego = 0.0f; // 0 = observa desde +Z hacia -Z
float inclinacionCamaraJuego = glm::radians(12.0f);
float distanciaCamaraJuego = DISTANCIA_CAMARA_JUEGO;
// 0 = camara TPS normal; 1 = camara apuntando. Transicion suave en segundos.
float mezclaApuntado = 0.0f;
bool apuntando = false;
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

// Cuatro velas: una en cada una de cuatro zonas de tierra removida del
// blendmap (canal azul), junto a una sepultura. Se evitan el sendero rojo y
// el centro de las lapidas. Coordenadas X/Z en unidades del terreno.
const std::array<glm::vec2, 4> POSICIONES_VELAS = {{{50.0f, -67.0f},
                                                   {-90.0f, -50.0f},
                                                   {-89.0f,  84.0f},
                                                   { 31.0f,  87.0f}}};
// Los seis parches azules del blendmap son reales; se iluminan solo cuatro
// zonas para conservar el rendimiento y evitar una escena sobrecargada.
glm::vec3 posicionFlamaVela(const glm::vec2& centro) {
    const float suelo = terreno.getHeightTerrain(centro.x, centro.y);
    const float altura = (ALTURA_FLAMA_LOCAL_VELA - APOYO_VELA.y) * ESCALA_VELA;
    return glm::vec3(centro.x, suelo + altura, centro.y);
}

enum class FaseMomia { Levantarse, Perseguir, Atacar, Reaccionar, Morir };
struct EstadoMomia {
    glm::vec2 posicion = glm::vec2(0.0f);
    bool haciaFin = true;
    float giroY = 0.0f;
    bool inicializada = false;
    bool obstaculoAnterior = false;
    // Segundos sin avanzar: evita disparar el loop cuando esta trabada.
    float segundosSinAvanzar = 1.0f;
    FaseMomia fase = FaseMomia::Levantarse;
    float tiempoFase = 0.0f;
    bool golpeRegistrado = false;
    int vida = VIDA_INICIAL_MOMIA;
};
std::array<EstadoMomia, 7> estadosMomias;
enum class EstadoPartida { MenuPrincipal, Jugando, Transicion, Pausa, Victoria, Derrota };
EstadoPartida estadoPartida = EstadoPartida::MenuPrincipal;
EstadoPartida faseAntesDePausa = EstadoPartida::Jugando;
int opcionMenu = 0;
// Cuando se detiene el juego, congelamos tambien el reloj de los huesos.
float relojAnimacionMariachi = 0.0f;
glm::vec2 posicionInicialMariachi(0.0f,48.0f);
int oleadaActual = 1;
float esperaOleada = 0.0f;
int enemigosVivos() {
    int restantes = 0;
    for (const auto& enemigo : estadosMomias)
        if (enemigo.inicializada && enemigo.fase != FaseMomia::Morir) ++restantes;
    return restantes;
}
void actualizarTituloPartida() {
    if (!ventana) return;
    std::string titulo = "Serenata de Ultratumba - Vida: " +
        std::to_string(mariachi.vida) + "/100";
    if (estadoPartida == EstadoPartida::MenuPrincipal) titulo += " - MENU PRINCIPAL";
    else if (estadoPartida == EstadoPartida::Pausa) titulo += " - PAUSA";
    else if (estadoPartida == EstadoPartida::Victoria) titulo += " - VICTORIA";
    else if (estadoPartida == EstadoPartida::Derrota) titulo += " - DERROTA";
    else titulo += " - Oleada " + std::to_string(oleadaActual) + "/3";
    glfwSetWindowTitle(ventana, titulo.c_str());
}


// -----------------------------------------------------------------------------
// AUDIO ESPACIAL OPENAL (WAV PCM16 MONO)
// Cada fuente pertenece a un emisor del mundo: revolver o una momia concreta.
// Los WAV mono se incluyen en Sounds/; los originales estereo no se modifican.
// Si no hay dispositivo de audio, el juego continua sin interrumpirse.
// -----------------------------------------------------------------------------
namespace AudioEspacial {
// Carga tardia de OpenAL: evita el cierre de Windows antes de main()
// cuando falta OpenAL32.dll (0xC0000135). Sin la DLL, el juego abre sin audio.
struct APIOpenAL {
#if defined(_WIN32)
    HMODULE biblioteca = nullptr;
#endif
    decltype(&::alcOpenDevice) alcOpenDevice = nullptr;
    decltype(&::alcCreateContext) alcCreateContext = nullptr;
    decltype(&::alcMakeContextCurrent) alcMakeContextCurrent = nullptr;
    decltype(&::alcDestroyContext) alcDestroyContext = nullptr;
    decltype(&::alcCloseDevice) alcCloseDevice = nullptr;
    decltype(&::alGenBuffers) alGenBuffers = nullptr;
    decltype(&::alBufferData) alBufferData = nullptr;
    decltype(&::alGetError) alGetError = nullptr;
    decltype(&::alDeleteBuffers) alDeleteBuffers = nullptr;
    decltype(&::alGenSources) alGenSources = nullptr;
    decltype(&::alSourcei) alSourcei = nullptr;
    decltype(&::alSourcef) alSourcef = nullptr;
    decltype(&::alSource3f) alSource3f = nullptr;
    decltype(&::alDistanceModel) alDistanceModel = nullptr;
    decltype(&::alListenerf) alListenerf = nullptr;
    decltype(&::alSourceStop) alSourceStop = nullptr;
    decltype(&::alSourcePlay) alSourcePlay = nullptr;
    decltype(&::alGetSourcei) alGetSourcei = nullptr;
    decltype(&::alListener3f) alListener3f = nullptr;
    decltype(&::alListenerfv) alListenerfv = nullptr;
    decltype(&::alSourcePause) alSourcePause = nullptr;
    decltype(&::alDeleteSources) alDeleteSources = nullptr;

    bool cargar() {
#if defined(_WIN32)
        if (biblioteca) return true;
        // OpenAL Soft / implementaciones de OpenAL para Windows.
        biblioteca = LoadLibraryA("OpenAL32.dll");
        if (!biblioteca) biblioteca = LoadLibraryA("libopenal-1.dll");
        if (!biblioteca) {
            std::cerr << "[OpenAL] AVISO: no se encontro OpenAL32.dll ni libopenal-1.dll.\n"
                      << "[OpenAL] El juego continuara SIN AUDIO; copia una DLL x64 compatible a bin/.\n";
            return false;
        }
#define CARGAR_SIMBOLO(nombre) do { \
    nombre = reinterpret_cast<decltype(nombre)>(GetProcAddress(biblioteca, #nombre)); \
    if (!nombre) { \
        std::cerr << "[OpenAL] Falta la funcion " #nombre " en la DLL.\n"; \
        descargar(); \
        return false; \
    } \
} while (false)
        CARGAR_SIMBOLO(alcOpenDevice);
        CARGAR_SIMBOLO(alcCreateContext);
        CARGAR_SIMBOLO(alcMakeContextCurrent);
        CARGAR_SIMBOLO(alcDestroyContext);
        CARGAR_SIMBOLO(alcCloseDevice);
        CARGAR_SIMBOLO(alGenBuffers);
        CARGAR_SIMBOLO(alBufferData);
        CARGAR_SIMBOLO(alGetError);
        CARGAR_SIMBOLO(alDeleteBuffers);
        CARGAR_SIMBOLO(alGenSources);
        CARGAR_SIMBOLO(alSourcei);
        CARGAR_SIMBOLO(alSourcef);
        CARGAR_SIMBOLO(alSource3f);
        CARGAR_SIMBOLO(alDistanceModel);
        CARGAR_SIMBOLO(alListenerf);
        CARGAR_SIMBOLO(alSourceStop);
        CARGAR_SIMBOLO(alSourcePlay);
        CARGAR_SIMBOLO(alGetSourcei);
        CARGAR_SIMBOLO(alListener3f);
        CARGAR_SIMBOLO(alListenerfv);
        CARGAR_SIMBOLO(alSourcePause);
        CARGAR_SIMBOLO(alDeleteSources);
#undef CARGAR_SIMBOLO
#else
        // El proyecto se distribuye en Windows; se conserva compilacion
        // con OpenAL instalado para comprobaciones en otros sistemas.
        alcOpenDevice = &::alcOpenDevice;
        alcCreateContext = &::alcCreateContext;
        alcMakeContextCurrent = &::alcMakeContextCurrent;
        alcDestroyContext = &::alcDestroyContext;
        alcCloseDevice = &::alcCloseDevice;
        alGenBuffers = &::alGenBuffers;
        alBufferData = &::alBufferData;
        alGetError = &::alGetError;
        alDeleteBuffers = &::alDeleteBuffers;
        alGenSources = &::alGenSources;
        alSourcei = &::alSourcei;
        alSourcef = &::alSourcef;
        alSource3f = &::alSource3f;
        alDistanceModel = &::alDistanceModel;
        alListenerf = &::alListenerf;
        alSourceStop = &::alSourceStop;
        alSourcePlay = &::alSourcePlay;
        alGetSourcei = &::alGetSourcei;
        alListener3f = &::alListener3f;
        alListenerfv = &::alListenerfv;
        alSourcePause = &::alSourcePause;
        alDeleteSources = &::alDeleteSources;
#endif
        std::cout << "[OpenAL] Biblioteca de audio cargada correctamente.\n";
        return true;
    }
    void descargar() {
#if defined(_WIN32)
        if (biblioteca) { FreeLibrary(biblioteca); biblioteca = nullptr; }
#endif
        alcOpenDevice = nullptr;
        alcCreateContext = nullptr;
        alcMakeContextCurrent = nullptr;
        alcDestroyContext = nullptr;
        alcCloseDevice = nullptr;
        alGenBuffers = nullptr;
        alBufferData = nullptr;
        alGetError = nullptr;
        alDeleteBuffers = nullptr;
        alGenSources = nullptr;
        alSourcei = nullptr;
        alSourcef = nullptr;
        alSource3f = nullptr;
        alDistanceModel = nullptr;
        alListenerf = nullptr;
        alSourceStop = nullptr;
        alSourcePlay = nullptr;
        alGetSourcei = nullptr;
        alListener3f = nullptr;
        alListenerfv = nullptr;
        alSourcePause = nullptr;
        alDeleteSources = nullptr;
    }
};
APIOpenAL api;

ALCdevice* dispositivo = nullptr;
ALCcontext* contexto = nullptr;
ALuint bufferDisparo = 0;
ALuint bufferAtaque = 0;
ALuint bufferLamento = 0;
ALuint bufferAndar = 0;
constexpr size_t MAX_FUENTES_DISPARO = 8;
std::array<ALuint, MAX_FUENTES_DISPARO> fuentesDisparo{};
std::array<ALuint, 7> fuentesAtaque{};
std::array<ALuint, 7> fuentesLamento{};
std::array<ALuint, 7> fuentesAndar{};
size_t siguienteDisparo = 0;
bool disponible = false;

std::uint16_t leer16(std::istream& f) {
    unsigned char b[2] = {};
    if (!f.read(reinterpret_cast<char*>(b), 2)) return 0;
    return static_cast<std::uint16_t>(b[0] | (b[1] << 8));
}
std::uint32_t leer32(std::istream& f) {
    unsigned char b[4] = {};
    if (!f.read(reinterpret_cast<char*>(b), 4)) return 0;
    return static_cast<std::uint32_t>(b[0]) |
           (static_cast<std::uint32_t>(b[1]) << 8) |
           (static_cast<std::uint32_t>(b[2]) << 16) |
           (static_cast<std::uint32_t>(b[3]) << 24);
}
ALuint cargarWavMono16(const char* ruta) {
    std::ifstream f(ruta, std::ios::binary);
    if (!f) { std::cerr << "[OpenAL] Falta: " << ruta << '\n'; return 0; }
    char riff[4] = {}, wave[4] = {};
    f.read(riff, 4);
    leer32(f); // tamano global del archivo RIFF
    f.read(wave, 4);
    if (std::memcmp(riff, "RIFF", 4) != 0 || std::memcmp(wave, "WAVE", 4) != 0) {
        std::cerr << "[OpenAL] WAV no valido: " << ruta << '\n'; return 0;
    }
    std::uint16_t formato = 0, canales = 0, bits = 0;
    std::uint32_t frecuencia = 0;
    std::vector<char> muestras;
    // WAV puede incorporar metadatos y chunks entre fmt y data.
    while (f) {
        char etiqueta[4] = {};
        if (!f.read(etiqueta, 4)) break;
        const std::uint32_t tamano = leer32(f);
        if (!f || tamano > 64u * 1024u * 1024u) break;
        if (std::memcmp(etiqueta, "fmt ", 4) == 0 && tamano >= 16) {
            formato = leer16(f);
            canales = leer16(f);
            frecuencia = leer32(f);
            leer32(f); // bytes/segundo
            leer16(f); // alineacion de bloque
            bits = leer16(f);
            f.seekg(static_cast<std::streamoff>(tamano - 16), std::ios::cur);
        } else if (std::memcmp(etiqueta, "data", 4) == 0) {
            muestras.resize(tamano);
            if (!f.read(muestras.data(), static_cast<std::streamsize>(tamano))) {
                muestras.clear(); break;
            }
        } else {
            f.seekg(static_cast<std::streamoff>(tamano), std::ios::cur);
        }
        if (tamano & 1u) f.seekg(1, std::ios::cur); // padding RIFF
    }
    if (formato != 1 || canales != 1 || bits != 16 || frecuencia == 0 ||
        muestras.empty() || muestras.size() % 2 != 0) {
        std::cerr << "[OpenAL] Se requiere WAV PCM16 MONO: " << ruta << '\n';
        return 0;
    }
    ALuint buffer = 0;
    api.alGenBuffers(1, &buffer);
    if (!buffer) return 0;
    api.alBufferData(buffer, AL_FORMAT_MONO16, muestras.data(),
                 static_cast<ALsizei>(muestras.size()), static_cast<ALsizei>(frecuencia));
    if (api.alGetError() != AL_NO_ERROR) {
        api.alDeleteBuffers(1, &buffer);
        std::cerr << "[OpenAL] No se pudo crear buffer para: " << ruta << '\n';
        return 0;
    }
    std::cout << "[OpenAL] Cargado " << ruta << " (" << frecuencia << " Hz, mono)\n";
    return buffer;
}

template <size_t N>
void crearFuentes(std::array<ALuint, N>& fuentes, ALuint buffer,
                  float volumen, float distanciaReferencia, float alcance) {
    if (!buffer) return;
    api.alGenSources(static_cast<ALsizei>(N), fuentes.data());
    for (ALuint fuente : fuentes) {
        if (!fuente) continue;
        api.alSourcei(fuente, AL_BUFFER, static_cast<ALint>(buffer));
        api.alSourcei(fuente, AL_SOURCE_RELATIVE, AL_FALSE);
        api.alSourcei(fuente, AL_LOOPING, AL_FALSE);
        api.alSourcef(fuente, AL_GAIN, volumen);
        api.alSourcef(fuente, AL_REFERENCE_DISTANCE, distanciaReferencia);
        api.alSourcef(fuente, AL_MAX_DISTANCE, alcance);
        api.alSourcef(fuente, AL_ROLLOFF_FACTOR, 1.0f);
        api.alSource3f(fuente, AL_VELOCITY, 0.0f, 0.0f, 0.0f);
    }
}

void inicializar() {
    if (!api.cargar()) return;
    dispositivo = api.alcOpenDevice(nullptr); // dispositivo predeterminado de Windows
    if (!dispositivo) {
        std::cerr << "[OpenAL] Sin dispositivo de audio; el juego seguira sin sonido.\n";
        api.descargar();
        return;
    }
    contexto = api.alcCreateContext(dispositivo, nullptr);
    if (!contexto || !api.alcMakeContextCurrent(contexto)) {
        std::cerr << "[OpenAL] No se pudo activar el contexto.\n";
        if (contexto) { api.alcDestroyContext(contexto); contexto = nullptr; }
        api.alcCloseDevice(dispositivo); dispositivo = nullptr;
        api.descargar();
        return;
    }
    // Atenuacion espacial lineal: el sonido se vuelve inaudible al llegar a AL_MAX_DISTANCE.
    // Con AL_INVERSE_DISTANCE_CLAMPED se seguia escuchando incluso muy lejos.
    api.alDistanceModel(AL_LINEAR_DISTANCE_CLAMPED);
    api.alListenerf(AL_GAIN, 1.0f);
    bufferDisparo = cargarWavMono16("../Sounds/Sonido_bala_mono.wav");
    bufferAtaque = cargarWavMono16("../Sounds/ataque_momia_mono.wav");
    bufferLamento = cargarWavMono16("../Sounds/lamento_momia_mono.wav");
    bufferAndar = cargarWavMono16("../Sounds/andar_momia_loop_mono.wav");
    crearFuentes(fuentesDisparo, bufferDisparo, 0.86f, 14.0f, 90.0f);
    crearFuentes(fuentesAtaque, bufferAtaque, 0.95f, 11.0f, 45.0f);
    crearFuentes(fuentesLamento, bufferLamento, 1.05f, 12.0f, 60.0f);
    // Sonido de respiracion/arrastre mientras caminan, una fuente 3D por momia.
    // Volumen discreto para que siete momias no opaquen disparos ni ataques.
    crearFuentes(fuentesAndar, bufferAndar, 0.30f, 7.0f, 42.0f);
    for (ALuint fuente : fuentesAndar)
        if (fuente) api.alSourcei(fuente, AL_LOOPING, AL_TRUE);
    disponible = bufferDisparo || bufferAtaque || bufferLamento || bufferAndar;
    std::cout << "[OpenAL] Audio espacial " << (disponible ? "ACTIVO" : "SIN ARCHIVOS")
              << "; listener sigue al mariachi, fuentes mono posicionales.\n";
    if (bufferAndar)
        std::cout << "[OpenAL] Andar momias: loop 3D por enemigo, solo mientras avanza.\n";
}

void lanzar(ALuint fuente, const glm::vec3& posicion) {
    if (!disponible || !fuente) return;
    api.alSourceStop(fuente); // una sola reproduccion por evento
    api.alSource3f(fuente, AL_POSITION, posicion.x, posicion.y, posicion.z);
    api.alSourcePlay(fuente);
}

void disparar(const glm::vec3& posicion) {
    if (!bufferDisparo) return;
    // Pool de fuentes: no se corta un disparo reciente al disparar de nuevo.
    for (size_t intento=0; intento<fuentesDisparo.size(); ++intento) {
        const size_t i = (siguienteDisparo + intento) % fuentesDisparo.size();
        ALint estado = AL_STOPPED;
        api.alGetSourcei(fuentesDisparo[i], AL_SOURCE_STATE, &estado);
        if (estado != AL_PLAYING && estado != AL_PAUSED) {
            lanzar(fuentesDisparo[i], posicion);
            siguienteDisparo = (i + 1) % fuentesDisparo.size();
            return;
        }
    }
    // A velocidad extrema, reutilizar la fuente mas antigua.
    lanzar(fuentesDisparo[siguienteDisparo], posicion);
    siguienteDisparo = (siguienteDisparo + 1) % fuentesDisparo.size();
}

glm::vec3 posicionMundoMomia(const glm::vec2& xz) {
    return glm::vec3(xz.x,
        terreno.getHeightTerrain(xz.x, xz.y) + ALTURA_OBJETIVO_MOMIA * 0.50f,
        xz.y);
}
void atacar(size_t indice, const glm::vec2& posicion) {
    if (indice < fuentesAtaque.size() && bufferAtaque)
        lanzar(fuentesAtaque[indice], posicionMundoMomia(posicion));
}
void morir(size_t indice, const glm::vec2& posicion) {
    if (indice < fuentesLamento.size() && bufferLamento)
        lanzar(fuentesLamento[indice], posicionMundoMomia(posicion));
}
void actualizar() {
    if (!disponible) return;
    // Listener a altura de la cabeza del protagonista; frente segun la camara TPS.
    const glm::vec3 pos(mariachi.posicion.x,
        terreno.getHeightTerrain(mariachi.posicion.x, mariachi.posicion.y) +
            ALTURA_OBJETIVO_MARIACHI * 0.62f, mariachi.posicion.y);
    api.alListener3f(AL_POSITION, pos.x, pos.y, pos.z);
    const ALfloat orientacion[6] = {
        -std::sin(anguloCamaraJuego), 0.0f, -std::cos(anguloCamaraJuego),
        0.0f, 1.0f, 0.0f
    };
    api.alListenerfv(AL_ORIENTATION, orientacion);
    api.alListener3f(AL_VELOCITY, 0.0f, 0.0f, 0.0f);
    for (size_t i=0; i<estadosMomias.size(); ++i) {
        if (!estadosMomias[i].inicializada) continue;
        const glm::vec3 p = posicionMundoMomia(estadosMomias[i].posicion);
        if (fuentesAtaque[i]) api.alSource3f(fuentesAtaque[i], AL_POSITION, p.x, p.y, p.z);
        if (fuentesLamento[i]) api.alSource3f(fuentesLamento[i], AL_POSITION, p.x, p.y, p.z);
        if (fuentesAndar[i]) {
            api.alSource3f(fuentesAndar[i], AL_POSITION, p.x, p.y, p.z);
            // La pausa se gestiona con alSourcePause/alSourcePlay; no detenerla
            // ni reiniciarla durante el menu de pausa.
            if (estadoPartida == EstadoPartida::Pausa) continue;
            const bool enJuego = estadoPartida == EstadoPartida::Jugando ||
                                 estadoPartida == EstadoPartida::Transicion;
            const bool caminando = enJuego && mostrarMomias &&
                estadosMomias[i].fase == FaseMomia::Perseguir &&
                estadosMomias[i].segundosSinAvanzar < 0.23f;
            ALint estadoFuente = AL_STOPPED;
            api.alGetSourcei(fuentesAndar[i], AL_SOURCE_STATE, &estadoFuente);
            if (caminando && estadoFuente != AL_PLAYING) {
                api.alSourcePlay(fuentesAndar[i]);
            } else if (!caminando &&
                       (estadoFuente == AL_PLAYING || estadoFuente == AL_PAUSED)) {
                api.alSourceStop(fuentesAndar[i]);
            }
        }
    }
    // Fuentes inactivas tras una oleada: impedir que continue un sonido viejo.
    if (estadoPartida != EstadoPartida::Pausa)
        for (size_t i=0; i<estadosMomias.size(); ++i)
            if (!estadosMomias[i].inicializada && fuentesAndar[i])
                api.alSourceStop(fuentesAndar[i]);
}
template <size_t N>
void operarFuentes(const std::array<ALuint,N>& fuentes, int operacion) {
    for (ALuint fuente : fuentes) {
        if (!fuente) continue;
        ALint estado = AL_STOPPED;
        api.alGetSourcei(fuente, AL_SOURCE_STATE, &estado);
        if (operacion==0) api.alSourceStop(fuente);
        if (operacion==1 && estado==AL_PLAYING) api.alSourcePause(fuente);
        if (operacion==2 && estado==AL_PAUSED) api.alSourcePlay(fuente);
    }
}
void operar(int op) {
    if (!disponible) return;
    operarFuentes(fuentesDisparo, op);
    operarFuentes(fuentesAtaque, op);
    operarFuentes(fuentesLamento, op);
    operarFuentes(fuentesAndar, op);
}
void detenerTodo() { operar(0); }
void pausar() { operar(1); }
void reanudar() { operar(2); }

void liberar() {
    if (!contexto) { api.descargar(); return; }
    detenerTodo();
    api.alDeleteSources(static_cast<ALsizei>(fuentesDisparo.size()), fuentesDisparo.data());
    api.alDeleteSources(static_cast<ALsizei>(fuentesAtaque.size()), fuentesAtaque.data());
    api.alDeleteSources(static_cast<ALsizei>(fuentesLamento.size()), fuentesLamento.data());
    api.alDeleteSources(static_cast<ALsizei>(fuentesAndar.size()), fuentesAndar.data());
    if (bufferDisparo) api.alDeleteBuffers(1, &bufferDisparo);
    if (bufferAtaque) api.alDeleteBuffers(1, &bufferAtaque);
    if (bufferLamento) api.alDeleteBuffers(1, &bufferLamento);
    if (bufferAndar) api.alDeleteBuffers(1, &bufferAndar);
    api.alcMakeContextCurrent(nullptr);
    api.alcDestroyContext(contexto);
    api.alcCloseDevice(dispositivo);
    contexto = nullptr; dispositivo = nullptr; disponible = false;
    api.descargar();
}
} // namespace AudioEspacial

void cambiarFaseMomia(EstadoMomia& estado, FaseMomia nueva) {
    // Lamento una sola vez al entrar en el estado Morir, no en cada frame.
    if (nueva == FaseMomia::Morir && estado.fase != FaseMomia::Morir) {
        for (size_t i=0; i<estadosMomias.size(); ++i) {
            if (&estado == &estadosMomias[i]) {
                AudioEspacial::morir(i, estado.posicion);
                break;
            }
        }
    }
    estado.fase = nueva;
    estado.tiempoFase = 0.0f;
    estado.segundosSinAvanzar = 1.0f;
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

// Los SBB/OBB de movimiento permanecen en XZ. Para evitar que la camara
// atraviese muros se usan OBB separadas con la ALTURA REAL del modelo.
struct ObstaculoCamara {
    AbstractModel::OBB caja;
    bool esSepultura = false;
};
std::vector<ObstaculoCamara> obstaculosCamara;

// Colision real de la barda: ocupacion de superficies verticales del OBJ.
// Cuatro cajas derivadas del AABB completo no coinciden necesariamente con
// los muros visibles (el porton y ornamentos pueden alterar sus extremos).
constexpr float TAMANO_CELDA_BARDA = 1.5f;
constexpr int RESOLUCION_BARDA = 202;
struct CeldaBarda {
    bool ocupada = false;
    float minimoY = std::numeric_limits<float>::max();
    float maximoY = -std::numeric_limits<float>::max();
};
std::vector<CeldaBarda> celdasBarda;
bool colisionGeometriaBarda = false;


// Distribucion de pasto generada en el arranque (un solo OBJ, muchas matrices).
std::vector<InstanciaDecorativa> instanciasPasto;

// HUD: dos sprites RGBA (marco y relleno) + texto bitmap dinamico de 5x7.
GLuint hudTexturaFondo = 0;
GLuint hudTexturaRelleno = 0;
GLuint hudPrograma = 0;
GLuint hudVAO = 0;
GLuint hudVBO = 0;
GLuint hudVAOTexto = 0;
GLuint hudVBOTexto = 0;
GLuint hudTexturaBlanca = 0;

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

// Cubemap nocturno NUEVO (seis caras, luna, montanas, cactus y estrellas).
// GL: +X, -X, +Y, -Y, +Z, -Z. Cada PNG es RGB de 768x768.
const std::string imagenesSkybox[6] = {
    "../Textures/skybox_nocturno_luna/noche_lunar_ft.png",
    "../Textures/skybox_nocturno_luna/noche_lunar_bk.png",
    "../Textures/skybox_nocturno_luna/noche_lunar_up.png",
    "../Textures/skybox_nocturno_luna/noche_lunar_dn.png",
    "../Textures/skybox_nocturno_luna/noche_lunar_rt.png",
    "../Textures/skybox_nocturno_luna/noche_lunar_lf.png"
};

void redimensionar(GLFWwindow*, int nuevoAncho, int nuevoAlto) {
    anchoActual = nuevoAncho;
    altoActual = nuevoAlto;
    glViewport(0, 0, anchoActual, altoActual);
}

void inicializarEstadosMomias();
void reiniciarPartidaCompleta();
void mostrarMenuPrincipal();
void alternarPausa();
void moverOpcionMenu(int movimiento);
void confirmarOpcionMenu();
void procesarMandoMenus();
int cantidadOpcionesMenu();

void teclado(GLFWwindow*, int tecla, int, int accion, int) {
    if (accion != GLFW_PRESS) return;
    // Navegacion completa por teclado; no requiere R para volver a jugar.
    if (tecla == GLFW_KEY_ESCAPE || tecla == GLFW_KEY_P) {
        if (estadoPartida == EstadoPartida::Jugando ||
            estadoPartida == EstadoPartida::Transicion ||
            estadoPartida == EstadoPartida::Pausa) alternarPausa();
        else if (estadoPartida == EstadoPartida::MenuPrincipal && tecla == GLFW_KEY_ESCAPE) salir = true;
        else if (estadoPartida == EstadoPartida::Victoria ||
                 estadoPartida == EstadoPartida::Derrota) mostrarMenuPrincipal();
        return;
    }
    if (estadoPartida == EstadoPartida::MenuPrincipal ||
        estadoPartida == EstadoPartida::Pausa ||
        estadoPartida == EstadoPartida::Victoria ||
        estadoPartida == EstadoPartida::Derrota) {
        if (tecla == GLFW_KEY_UP || tecla == GLFW_KEY_W) moverOpcionMenu(-1);
        else if (tecla == GLFW_KEY_DOWN || tecla == GLFW_KEY_S) moverOpcionMenu(1);
        else if (tecla == GLFW_KEY_ENTER || tecla == GLFW_KEY_KP_ENTER ||
                 tecla == GLFW_KEY_SPACE) confirmarOpcionMenu();
        return;
    }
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
    // R queda como atajo de depuracion durante la partida; los menus son la ruta normal.
    if (tecla == GLFW_KEY_R && mariachiCargado) reiniciarPartidaCompleta();
    if (tecla == GLFW_KEY_K && mariachiCargado && mariachiClipsCargados[3]) {
        mariachi.muerto = true;
        mariachi.vida = 0;
        mariachi.segundosMuerte = 0.0f;
        mariachi.animacion = AnimacionMariachi::Death;
        estadoPartida = EstadoPartida::Derrota;
        actualizarTituloPartida();
        opcionMenu = 0;
        std::cout << "[Mariachi] Prueba de muerte (K); menu de derrota disponible.\n";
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
    // Ajustar la escala de las momias en vivo sin moverlas del terreno.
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
                                          DISTANCIA_CAMARA_MIN, DISTANCIA_CAMARA_MAX);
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
    mandoXbox.gatilloIzquierdo =
        estado.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] > UMBRAL_GATILLO_APUNTAR;
    mandoXbox.botonVer = (estado.buttons[GLFW_GAMEPAD_BUTTON_BACK] == GLFW_PRESS);
    mandoXbox.botonInicio = (estado.buttons[GLFW_GAMEPAD_BUTTON_START] == GLFW_PRESS);
    mandoXbox.botonA = (estado.buttons[GLFW_GAMEPAD_BUTTON_A] == GLFW_PRESS);
    mandoXbox.botonB = (estado.buttons[GLFW_GAMEPAD_BUTTON_B] == GLFW_PRESS);
    mandoXbox.crucetaArriba = (estado.buttons[GLFW_GAMEPAD_BUTTON_DPAD_UP] == GLFW_PRESS);
    mandoXbox.crucetaAbajo = (estado.buttons[GLFW_GAMEPAD_BUTTON_DPAD_DOWN] == GLFW_PRESS);
    mandoXbox.botonLB = (estado.buttons[GLFW_GAMEPAD_BUTTON_LEFT_BUMPER] == GLFW_PRESS);
    mandoXbox.botonRB = (estado.buttons[GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER] == GLFW_PRESS);

    // Un cambio por pulsacion; no activar/desactivar C decenas de veces.
    if (mandoXbox.botonVer && !botonVerAnterior &&
        (estadoPartida == EstadoPartida::Jugando || estadoPartida == EstadoPartida::Transicion)) {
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
                  << estado.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER]
                  << " LT=" << estado.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER]
                  << '\n';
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



// ================== HUD DE VIDA (OpenGL 3.3 Core) =====================
// Sprite 2D simple: no depende de FreeType ni cambia los shaders 3D.
// El relleno se recorta con UV y geometria: exactamente mariachi.vida/100.
GLuint compilarShaderHUD(GLenum tipo, const char* codigo) {
    const GLuint shader = glCreateShader(tipo);
    glShaderSource(shader, 1, &codigo, nullptr);
    glCompileShader(shader);
    GLint correcto = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &correcto);
    if (correcto != GL_TRUE) {
        char registro[1024] = {};
        glGetShaderInfoLog(shader, 1023, nullptr, registro);
        std::cerr << "[HUD] Error compilando shader: " << registro << '\n';
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool inicializarHUD() {
    hudTexturaFondo = cargarTextura2D("../Textures/HUD/vida_fondo_talaso.png");
    hudTexturaRelleno = cargarTextura2D("../Textures/HUD/vida_relleno_talaso.png");
    if (!hudTexturaFondo || !hudTexturaRelleno) {
        std::cerr << "[HUD] Faltan las dos imagenes PNG dentro de Textures/HUD/.\n";
        return false;
    }
    static const char* vertexShader = R"GLSL(#version 330 core
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aTex;
out vec2 uv;
void main() { gl_Position = vec4(aPos, 0.0, 1.0); uv = aTex; }
)GLSL";
    static const char* fragmentShader = R"GLSL(#version 330 core
in vec2 uv;
out vec4 fragColor;
uniform sampler2D imagen;
uniform vec4 tinte;
void main() { fragColor = texture(imagen, uv) * tinte; }
)GLSL";
    const GLuint vert = compilarShaderHUD(GL_VERTEX_SHADER, vertexShader);
    const GLuint frag = compilarShaderHUD(GL_FRAGMENT_SHADER, fragmentShader);
    if (!vert || !frag) {
        if (vert) glDeleteShader(vert);
        if (frag) glDeleteShader(frag);
        return false;
    }
    hudPrograma = glCreateProgram();
    glAttachShader(hudPrograma, vert);
    glAttachShader(hudPrograma, frag);
    glLinkProgram(hudPrograma);
    glDeleteShader(vert);
    glDeleteShader(frag);
    GLint enlazado = GL_FALSE;
    glGetProgramiv(hudPrograma, GL_LINK_STATUS, &enlazado);
    if (enlazado != GL_TRUE) {
        char registro[1024] = {};
        glGetProgramInfoLog(hudPrograma, 1023, nullptr, registro);
        std::cerr << "[HUD] Error enlazando programa: " << registro << '\n';
        glDeleteProgram(hudPrograma);
        hudPrograma = 0;
        return false;
    }
    glGenVertexArrays(1, &hudVAO);
    glGenBuffers(1, &hudVBO);
    glBindVertexArray(hudVAO);
    glBindBuffer(GL_ARRAY_BUFFER, hudVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float)*24, nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float)*4, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(float)*4,
                          reinterpret_cast<void*>(sizeof(float)*2));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    // Segundo buffer para texto bitmap 5x7: ninguna imagen/fuente externa.
    glGenVertexArrays(1, &hudVAOTexto);
    glGenBuffers(1, &hudVBOTexto);
    glBindVertexArray(hudVAOTexto);
    glBindBuffer(GL_ARRAY_BUFFER, hudVBOTexto);
    glBufferData(GL_ARRAY_BUFFER, sizeof(float) * 24, nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float)*4, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(float)*4,
                          reinterpret_cast<void*>(sizeof(float)*2));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    // Una textura blanca de un pixel, coloreada por el shader del HUD.
    glGenTextures(1, &hudTexturaBlanca);
    glBindTexture(GL_TEXTURE_2D, hudTexturaBlanca);
    const unsigned char pixel[4] = {255, 255, 255, 255};
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(hudPrograma);
    glUniform1i(glGetUniformLocation(hudPrograma, "imagen"), 0);
    glUniform4f(glGetUniformLocation(hudPrograma, "tinte"), 1, 1, 1, 1);
    glUseProgram(0);
    return true;
}

void dibujarSpriteHUD(GLuint textura, float x, float y, float ancho, float alto,
                      float pantallaAncho, float pantallaAlto,
                      bool voltearVerticalmente = false) {
    // Coordenadas de pantalla con origen en la esquina inferior izquierda.
    const float izquierda = 2.0f * x / pantallaAncho - 1.0f;
    const float derecha   = 2.0f * (x + ancho) / pantallaAncho - 1.0f;
    const float abajo     = 2.0f * y / pantallaAlto - 1.0f;
    const float arriba    = 2.0f * (y + alto) / pantallaAlto - 1.0f;

    // Las imagenes HUD se cargan desde PNG en orientacion superior->inferior.
    // Invertir V en el sprite hace que la calavera y la cruz queden arriba.
    const float vAbajo = voltearVerticalmente ? 1.0f : 0.0f;
    const float vArriba = voltearVerticalmente ? 0.0f : 1.0f;
    const float vertices[24] = {
        izquierda, abajo,   0.0f, vAbajo,
        derecha,   abajo,   1.0f, vAbajo,
        derecha,   arriba,  1.0f, vArriba,
        izquierda, abajo,   0.0f, vAbajo,
        derecha,   arriba,  1.0f, vArriba,
        izquierda, arriba,  0.0f, vArriba
    };
    glBindTexture(GL_TEXTURE_2D, textura);
    glBindBuffer(GL_ARRAY_BUFFER, hudVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(vertices), vertices);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

// El relleno se recorta por la geometria del quad y las UV: sin glScissor,
// manteniendo el lado IZQUIERDO fijo y el porcentaje de vida exacto.
void dibujarSpriteVidaRecortado(GLuint textura, float x, float y,
                               float ancho, float alto, float porcentaje,
                               float pantallaAncho, float pantallaAlto) {
    if (porcentaje <= 0.0f) return;
    porcentaje = glm::clamp(porcentaje, 0.0f, 1.0f);
    const float xDerecha = x + ancho * porcentaje;
    const float izquierda = 2.0f*x/pantallaAncho-1.0f;
    const float derecha = 2.0f*xDerecha/pantallaAncho-1.0f;
    const float abajo = 2.0f*y/pantallaAlto-1.0f;
    const float arriba = 2.0f*(y+alto)/pantallaAlto-1.0f;
    const float datos[24] = {
        izquierda, abajo, 0,1, derecha, abajo, porcentaje,1,
        derecha, arriba, porcentaje,0, izquierda, abajo,0,1,
        derecha, arriba,porcentaje,0, izquierda,arriba,0,0
    };
    glBindTexture(GL_TEXTURE_2D, textura);
    glBindBuffer(GL_ARRAY_BUFFER, hudVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(datos), datos);
    glDrawArrays(GL_TRIANGLES,0,6);
}

// Glifos bitmap 5x7 generados por geometria: text-rendering sin dependencias nuevas.
std::array<std::uint8_t, 7> glifoTextoHUD(char letra) {
    switch (letra) {
        case 'A': return {{0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001}};
        case 'B': return {{0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110}};
        case 'C': return {{0b01111, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b01111}};
        case 'D': return {{0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110}};
        case 'E': return {{0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111}};
        case 'F': return {{0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b10000}};
        case 'G': return {{0b01111, 0b10000, 0b10000, 0b10111, 0b10001, 0b10001, 0b01111}};
        case 'H': return {{0b10001, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001}};
        case 'I': return {{0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b11111}};
        case 'J': return {{0b00111, 0b00010, 0b00010, 0b00010, 0b10010, 0b10010, 0b01100}};
        case 'K': return {{0b10001, 0b10010, 0b10100, 0b11000, 0b10100, 0b10010, 0b10001}};
        case 'L': return {{0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111}};
        case 'M': return {{0b10001, 0b11011, 0b10101, 0b10101, 0b10001, 0b10001, 0b10001}};
        case 'N': return {{0b10001, 0b11001, 0b10101, 0b10011, 0b10001, 0b10001, 0b10001}};
        case 'O': return {{0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110}};
        case 'P': return {{0b11110, 0b10001, 0b10001, 0b11110, 0b10000, 0b10000, 0b10000}};
        case 'Q': return {{0b01110, 0b10001, 0b10001, 0b10001, 0b10101, 0b10010, 0b01101}};
        case 'R': return {{0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001}};
        case 'S': return {{0b01111, 0b10000, 0b10000, 0b01110, 0b00001, 0b00001, 0b11110}};
        case 'T': return {{0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100}};
        case 'U': return {{0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110}};
        case 'V': return {{0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01010, 0b00100}};
        case 'W': return {{0b10001, 0b10001, 0b10001, 0b10101, 0b10101, 0b10101, 0b01010}};
        case 'X': return {{0b10001, 0b10001, 0b01010, 0b00100, 0b01010, 0b10001, 0b10001}};
        case 'Y': return {{0b10001, 0b10001, 0b01010, 0b00100, 0b00100, 0b00100, 0b00100}};
        case 'Z': return {{0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b11111}};
        case '0': return {{0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110}};
        case '1': return {{0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110}};
        case '2': return {{0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b01000, 0b11111}};
        case '3': return {{0b11110, 0b00001, 0b00001, 0b01110, 0b00001, 0b00001, 0b11110}};
        case '4': return {{0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010}};
        case '5': return {{0b11111, 0b10000, 0b10000, 0b11110, 0b00001, 0b00001, 0b11110}};
        case '6': return {{0b01110, 0b10000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110}};
        case '7': return {{0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000}};
        case '8': return {{0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110}};
        case '9': return {{0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00001, 0b01110}};
        case ':': return {{0b00000, 0b00100, 0b00100, 0b00000, 0b00100, 0b00100, 0b00000}};
        case '/': return {{0b00001, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b10000}};
        case '-': return {{0b00000, 0b00000, 0b00000, 0b11111, 0b00000, 0b00000, 0b00000}};
        case ' ': return {{0b00000, 0b00000, 0b00000, 0b00000, 0b00000, 0b00000, 0b00000}};
        default: return {{0,0,0,0,0,0,0}};
    }
}

void dibujarTextoHUD(const std::string& cadena, float x, float y,
                     float escala, float pantallaAncho, float pantallaAlto,
                     const glm::vec4& color) {
    if (!hudVAOTexto || !hudVBOTexto || !hudTexturaBlanca) return;
    std::vector<float> datos;
    datos.reserve(cadena.size() * 7 * 5 * 6 * 4);
    for (size_t i=0; i<cadena.size(); ++i) {
        const auto glifo = glifoTextoHUD(cadena[i]);
        for (int fila=0; fila<7; ++fila) {
            for (int col=0; col<5; ++col) {
                if ((glifo[fila] & (1U << (4-col))) == 0) continue;
                const float px = x + (static_cast<float>(i)*6.0f+col)*escala;
                const float py = y + static_cast<float>(6-fila)*escala;
                const float x0=2.0f*px/pantallaAncho-1.0f;
                const float y0=2.0f*py/pantallaAlto-1.0f;
                const float x1=2.0f*(px+escala)/pantallaAncho-1.0f;
                const float y1=2.0f*(py+escala)/pantallaAlto-1.0f;
                const float cuadro[24] = {x0,y0,0,0, x1,y0,1,0,
                    x1,y1,1,1, x0,y0,0,0, x1,y1,1,1, x0,y1,0,1};
                datos.insert(datos.end(),cuadro,cuadro+24);
            }
        }
    }
    if (datos.empty()) return;
    glUniform4f(glGetUniformLocation(hudPrograma,"tinte"),
                color.r,color.g,color.b,color.a);
    glBindTexture(GL_TEXTURE_2D, hudTexturaBlanca);
    glBindVertexArray(hudVAOTexto);
    glBindBuffer(GL_ARRAY_BUFFER, hudVBOTexto);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(datos.size()*sizeof(float)),
                 datos.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(datos.size()/4));
    glBindVertexArray(hudVAO);
    glUniform4f(glGetUniformLocation(hudPrograma,"tinte"),1,1,1,1);
}

void dibujarRectanguloHUD(float x, float y, float ancho, float alto,
                          float pantallaAncho, float pantallaAlto,
                          const glm::vec4& color) {
    glUniform4f(glGetUniformLocation(hudPrograma,"tinte"),
                color.r,color.g,color.b,color.a);
    dibujarSpriteHUD(hudTexturaBlanca,x,y,ancho,alto,pantallaAncho,pantallaAlto);
    glUniform4f(glGetUniformLocation(hudPrograma,"tinte"),1,1,1,1);
}

void dibujarHUDVida() {
    if (!hudPrograma || !hudTexturaFondo || !hudTexturaRelleno || !hudVAO) return;
    if (!mariachiCargado || anchoActual<=0 || altoActual<=0) return;
    GLint viewport[4] = {};
    glGetIntegerv(GL_VIEWPORT, viewport);
    const float pantallaAncho = static_cast<float>(viewport[2]);
    const float pantallaAlto = static_cast<float>(viewport[3]);
    if (pantallaAncho<=0 || pantallaAlto<=0) return;

    // Aspecto original del marco 2172 x 537. 30% del ancho en 1280px.
    const float factor = pantallaAncho/static_cast<float>(anchoActual);
    const float anchoMarco = glm::clamp(pantallaAncho*0.30f, 235.0f*factor, 425.0f*factor);
    const float altoMarco = anchoMarco * (537.0f/2172.0f);
    const float xMarco = 20.0f*factor;
    const float yMarco = 20.0f*factor;

    const GLboolean profundidad = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean recorte = glIsEnabled(GL_SCISSOR_TEST);
    const GLboolean culling = glIsEnabled(GL_CULL_FACE);
    const GLboolean mezcla = glIsEnabled(GL_BLEND);
    GLboolean profundidadEscribible = GL_TRUE;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &profundidadEscribible);
    GLint programaPrevio = 0, vaoPrevio = 0, texturaPrevia = 0, bufferPrevio=0, texturaActiva=0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &programaPrevio);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vaoPrevio);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &bufferPrevio);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &texturaActiva);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &texturaPrevia);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_SCISSOR_TEST);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(hudPrograma);
    glUniform4f(glGetUniformLocation(hudPrograma,"tinte"),1,1,1,1);
    glBindVertexArray(hudVAO);

    if (estadoPartida != EstadoPartida::MenuPrincipal) {
    // Marco fijo, en la orientacion correcta (calavera y cruz hacia arriba).
    dibujarSpriteHUD(hudTexturaFondo, xMarco, yMarco,
                     anchoMarco, altoMarco, pantallaAncho, pantallaAlto, true);

    // Hueco interior medido sobre vida_fondo_talaso.png (2172x537).
    // Coordenadas relativas al MARCO, no a la pantalla. No invade ornamentos.
    const float xRelleno = xMarco + anchoMarco * 0.158f;
    const float yRelleno = yMarco + altoMarco * 0.276f;
    const float anchoRelleno = anchoMarco * 0.752f;
    const float altoRelleno = altoMarco * 0.248f;
    const float proporcionVida = glm::clamp(static_cast<float>(mariachi.vida)/100.0f,
                                             0.0f, 1.0f);
    dibujarSpriteVidaRecortado(hudTexturaRelleno, xRelleno, yRelleno,
                               anchoRelleno, altoRelleno, proporcionVida,
                               pantallaAncho, pantallaAlto);

    // Lectura numerica: debe coincidir EXACTAMENTE con la misma vida del HUD.
    const float tamanoFuente = std::max(1.5f, pantallaAncho/640.0f);
    dibujarTextoHUD("VIDA " + std::to_string(mariachi.vida) + "/100",
                   xMarco + anchoMarco*0.09f, yMarco + altoMarco + 8.0f*factor,
                   tamanoFuente,pantallaAncho,pantallaAlto,glm::vec4(1.0f,0.92f,0.84f,1.0f));

    // Informacion de oleadas, independiente del arte de la barra de vida.
    const float anchoEtiqueta = 210.0f*factor;
    const float xEtiqueta = pantallaAncho - anchoEtiqueta - 25.0f*factor;
    dibujarRectanguloHUD(xEtiqueta-12.0f*factor,pantallaAlto-98.0f*factor,
                        anchoEtiqueta+18.0f*factor,75.0f*factor,
                        pantallaAncho,pantallaAlto,glm::vec4(0.055f,0.04f,0.06f,0.68f));
    dibujarTextoHUD("OLEADA " + std::to_string(oleadaActual) + "/3",
                   xEtiqueta,pantallaAlto-54.0f*factor,tamanoFuente*1.15f,
                   pantallaAncho,pantallaAlto,glm::vec4(1.0f,0.87f,0.62f,1.0f));
    dibujarTextoHUD("ENEMIGOS " + std::to_string(enemigosVivos()),
                   xEtiqueta,pantallaAlto-84.0f*factor,tamanoFuente,
                   pantallaAncho,pantallaAlto,glm::vec4(1.0f,0.96f,0.9f,1.0f));

    if (estadoPartida == EstadoPartida::Transicion) {
        dibujarTextoHUD(oleadaActual < 3 ? "SIGUIENTE OLEADA" : "OLEADAS COMPLETADAS",
            pantallaAncho*0.37f,pantallaAlto*0.70f,tamanoFuente*1.4f,
            pantallaAncho,pantallaAlto,glm::vec4(1,0.9f,0.6f,1));
    }

    } // HUD de partida: oculto en menu principal.

    // Mira simple tipo "+". Solo aparece mientras se mantiene LT o clic derecho.
    // Se dibuja al final del HUD, por encima de todos los demas elementos.
    if (apuntando && camaraSeguimiento && !mariachi.muerto &&
        (estadoPartida == EstadoPartida::Jugando ||
         estadoPartida == EstadoPartida::Transicion)) {
        const float cx = pantallaAncho * 0.5f;
        const float cy = pantallaAlto * 0.5f;
        const float s = glm::clamp(pantallaAlto / 720.0f, 0.7f, 1.6f);
        // Contorno oscuro para contraste contra cielo y lapidas claras.
        dibujarRectanguloHUD(cx - 13.0f*s, cy - 2.0f*s, 26.0f*s, 4.0f*s,
            pantallaAncho, pantallaAlto, glm::vec4(0.03f,0.025f,0.025f,0.9f));
        dibujarRectanguloHUD(cx - 2.0f*s, cy - 13.0f*s, 4.0f*s, 26.0f*s,
            pantallaAncho, pantallaAlto, glm::vec4(0.03f,0.025f,0.025f,0.9f));
        // Trazo interior crema, acorde con el HUD Talaso.
        dibujarRectanguloHUD(cx - 10.0f*s, cy - 1.0f*s, 20.0f*s, 2.0f*s,
            pantallaAncho, pantallaAlto, glm::vec4(0.98f,0.92f,0.79f,1.0f));
        dibujarRectanguloHUD(cx - 1.0f*s, cy - 10.0f*s, 2.0f*s, 20.0f*s,
            pantallaAncho, pantallaAlto, glm::vec4(0.98f,0.92f,0.79f,1.0f));
    }

    // Menus por texto (sin sprites): capa oscura, titulo, opciones seleccionables.
    if (estadoPartida == EstadoPartida::MenuPrincipal ||
        estadoPartida == EstadoPartida::Pausa ||
        estadoPartida == EstadoPartida::Victoria ||
        estadoPartida == EstadoPartida::Derrota) {
        const float u = glm::clamp(pantallaAlto / 720.0f, 0.7f, 1.65f);
        const float texto = glm::clamp(3.4f*u, 2.0f, 5.5f);
        const float tituloTamano = texto*1.85f;
        const float centroX = pantallaAncho*0.5f;
        const float centroY = pantallaAlto*0.5f;
        const float panelAncho = std::min(790.0f*u,pantallaAncho*0.90f);
        const float panelAlto = 405.0f*u;
        dibujarRectanguloHUD(0,0,pantallaAncho,pantallaAlto,
                pantallaAncho,pantallaAlto,glm::vec4(0.012f,0.010f,0.017f,0.68f));
        dibujarRectanguloHUD(centroX-panelAncho/2,centroY-panelAlto/2,
                panelAncho,panelAlto,pantallaAncho,pantallaAlto,
                glm::vec4(0.085f,0.055f,0.060f,0.91f));
        dibujarRectanguloHUD(centroX-panelAncho/2,centroY+panelAlto/2-7*u,
                panelAncho,7*u,pantallaAncho,pantallaAlto,
                glm::vec4(0.83f,0.53f,0.23f,1));

        std::string tituloMenu;
        std::array<std::string,3> opciones = {{"","",""}};
        int total = cantidadOpcionesMenu();
        switch (estadoPartida) {
            case EstadoPartida::MenuPrincipal:
                tituloMenu = "SERENATA DE ULTRATUMBA";
                opciones = {{"INICIAR PARTIDA","SALIR",""}};
                break;
            case EstadoPartida::Pausa:
                tituloMenu = "PAUSA";
                opciones = {{"CONTINUAR","REINICIAR PARTIDA","MENU PRINCIPAL"}};
                break;
            case EstadoPartida::Victoria:
                tituloMenu = "VICTORIA";
                opciones = {{"JUGAR DE NUEVO","MENU PRINCIPAL",""}};
                break;
            case EstadoPartida::Derrota:
                tituloMenu = "DERROTA";
                opciones = {{"REINTENTAR","MENU PRINCIPAL",""}};
                break;
            default: break;
        }
        const auto textoCentrado = [&](const std::string& cadena,float y,
                                       float tamano,const glm::vec4& color) {
            const float anchoTexto = static_cast<float>(cadena.size())*6.0f*tamano;
            dibujarTextoHUD(cadena,centroX-anchoTexto*0.5f,y,tamano,
                           pantallaAncho,pantallaAlto,color);
        };
        const glm::vec4 crema(0.98f,0.90f,0.75f,1.0f);
        const float tamanoTituloAjustado = std::min(tituloTamano,
            panelAncho*0.87f / std::max(6.0f,static_cast<float>(tituloMenu.size())*6.0f));
        textoCentrado(tituloMenu,centroY+panelAlto*0.27f,tamanoTituloAjustado,
            estadoPartida == EstadoPartida::Derrota ?
                glm::vec4(0.93f,0.36f,0.33f,1) : crema);
        // Texto de ambiente, compatible con todos los glifos 5x7.
        textoCentrado("SELECCIONA UNA OPCION",centroY+panelAlto*0.13f,
                texto*0.65f,glm::vec4(0.75f,0.72f,0.68f,1));
        for (int i=0;i<total;++i) {
            const float y = centroY+panelAlto*0.00f-i*73.0f*u;
            const bool seleccionado = (i == opcionMenu);
            if (seleccionado) {
                dibujarRectanguloHUD(centroX-panelAncho*0.38f,y-11*u,
                    panelAncho*0.76f,46*u,pantallaAncho,pantallaAlto,
                    glm::vec4(0.34f,0.16f,0.10f,0.96f));
                dibujarRectanguloHUD(centroX-panelAncho*0.38f,y-11*u,
                    6*u,46*u,pantallaAncho,pantallaAlto,
                    glm::vec4(0.96f,0.73f,0.35f,1));
            }
            textoCentrado(opciones[i],y,texto,
                seleccionado ? crema : glm::vec4(0.69f,0.66f,0.62f,1));
        }
        textoCentrado(estadoPartida == EstadoPartida::Pausa ?
            "START O B  VOLVER" : "STICK O FLECHAS  A O ENTER",
            centroY-panelAlto*0.43f,
            texto*0.63f,glm::vec4(0.82f,0.77f,0.67f,1));
    }

    // Medidor de FPS discreto, siempre visible en la esquina superior izquierda.
    // Dibujo tras los menus para que pueda consultarse incluso en pausa.
    const float escalaFPS = glm::clamp(pantallaAlto / 720.0f, 0.7f, 1.7f);
    const float xFPS = 20.0f * escalaFPS;
    const float yFPS = pantallaAlto - 58.0f * escalaFPS;
    dibujarRectanguloHUD(xFPS, yFPS, 128.0f * escalaFPS,
                         38.0f * escalaFPS, pantallaAncho, pantallaAlto,
                         glm::vec4(0.055f, 0.04f, 0.06f, 0.72f));
    const glm::vec4 colorFPS = fpsMostrados < 0
        ? glm::vec4(0.80f, 0.77f, 0.73f, 1.0f)
        : fpsMostrados < 30
            ? glm::vec4(1.0f, 0.42f, 0.36f, 1.0f)
            : fpsMostrados < 45
                ? glm::vec4(1.0f, 0.81f, 0.42f, 1.0f)
                : glm::vec4(0.72f, 0.96f, 0.76f, 1.0f);
    dibujarTextoHUD(fpsMostrados < 0 ? "FPS: --" :
                    "FPS: " + std::to_string(fpsMostrados),
                    xFPS + 12.0f * escalaFPS,
                    yFPS + 11.0f * escalaFPS,
                    2.0f * escalaFPS, pantallaAncho, pantallaAlto, colorFPS);

    glBindVertexArray(static_cast<GLuint>(vaoPrevio));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(bufferPrevio));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texturaPrevia));
    glActiveTexture(static_cast<GLenum>(texturaActiva));
    glUseProgram(static_cast<GLuint>(programaPrevio));
    glDepthMask(profundidadEscribible);
    if (profundidad) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (culling) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
    if (!mezcla) glDisable(GL_BLEND);
    if (recorte) glEnable(GL_SCISSOR_TEST);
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
            std::cout << "[Skybox nocturno] Cara " << (i+1) << "/6 cargada: "
                      << imagenesSkybox[i] << '\n';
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

bool inicializarSombras() {
    // Mapa 2048^2 de profundidad 24 bits para un escenario de 300 unidades.
    glGenFramebuffers(1, &framebufferSombras);
    glGenTextures(1, &texturaProfundidadSombras);
    glBindTexture(GL_TEXTURE_2D, texturaProfundidadSombras);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24,
                 RESOLUCION_SOMBRAS, RESOLUCION_SOMBRAS, 0,
                 GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const GLfloat borde[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borde);
    glBindFramebuffer(GL_FRAMEBUFFER, framebufferSombras);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                           GL_TEXTURE_2D, texturaProfundidadSombras, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    const GLenum estado = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    if (estado != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "[Shadow mapping] ERROR: framebuffer incompleto (" << estado
                  << "). Las sombras obligatorias no estan disponibles en esta GPU.\n";
        return false;
    }
    // Mantener EXACTAMENTE la misma direccion para iluminar y proyectar.
    // Enfoque oblicuo: las lapidas proyectan sombras observables en el suelo.
    const glm::mat4 vistaLuz = glm::lookAt(-DIRECCION_LUZ_LUNAR * 285.0f,
                                           glm::vec3(0.0f, 0.0f, 0.0f),
                                           glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::mat4 proyeccionLuz = glm::ortho(-218.0f, 218.0f,
                                               -218.0f, 218.0f,
                                                 1.0f, 630.0f);
    matrizLuz = proyeccionLuz * vistaLuz;
    std::cout << "[Shadow mapping] Mapa 2048x2048 listo; luz lunar oblicua.\n";
    return true;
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
    shaderProfundidad.initialize("../Shaders/shadow_mapping_depth.vs",
                                 "../Shaders/shadow_mapping_depth.fs");
    // El main por si solo NO modifica el shader externo. Detectar el caso
    // silencioso en el que se instalo el CPP pero no los archivos de Shaders.
    const bool shaderNieblaListo =
        shaderIluminacion.getUniformLocation("usarNiebla") >= 0 &&
        shaderIluminacion.getUniformLocation("nieblaColor") >= 0 &&
        shaderIluminacion.getUniformLocation("nieblaAlturaBase") >= 0 &&
        shaderIluminacion.getUniformLocation("nieblaAlturaTope") >= 0;
    const bool shaderSombrasListo =
        shaderIluminacion.getUniformLocation("shadowMap") >= 0 &&
        shaderIluminacion.getUniformLocation("lightSpaceMatrix") >= 0;
    if (!shaderNieblaListo || !shaderSombrasListo) {
        std::cerr << "\n[ERROR EFECTOS] El shader ../Shaders/multipleLights.fs "
                     "no contiene los uniforms de niebla y sombras.\n"
                     "  COPIA TODOS los archivos de la carpeta Shaders/ del ZIP "
                     "a D:/Proyecto_CGA_VJ/Shaders/.\n"
                     "  No basta con reemplazar main.cpp.\n\n";
    } else {
        std::cout << "[Shaders] NIEBLA y SHADOW MAP: uniforms verificados.\n";
    }
    sombrasDisponibles = inicializarSombras();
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

    // Assets elegidos del HUD; cargarlos una sola vez.
    inicializarHUD();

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

    // Modelo de vela cargado UNA sola vez; materiales y texturas relativos
    // a models/Vela/ (igual que las lapidas). Si falta el OBJ, se omiten
    // tambien las cuatro luces para evitar iluminacion sin fuente visible.
    std::ifstream archivoVela(RUTA_VELA, std::ios::binary);
    if (archivoVela.good()) {
        archivoVela.close();
        modeloVela.loadModel(RUTA_VELA);
        modeloVela.setShader(&shaderIluminacion);
        velaCargada = !modeloVela.getMeshes().empty();
        if (velaCargada)
            std::cout << "[Velas] Modelo cargado una vez: " << RUTA_VELA
                      << "; cuatro instancias en zonas de tierra removida.\n";
        else
            std::cerr << "[Velas] Error al importar la geometria de vela.obj.\n";
    } else {
        std::cerr << "[Velas] No se encontro " << RUTA_VELA
                  << ". Incluye vela.obj, vela.mtl y las texturas en models/Vela/.\n";
    }

    // La bala original mide apenas 0.015 unidades sobre X y esta fuera
    // del origen: su matriz se centra y se escala al dibujar cada particula.
    std::ifstream archivoBala(RUTA_BALA, std::ios::binary);
    if (archivoBala.good()) {
        archivoBala.close();
        modeloBala.loadModel(RUTA_BALA);
        modeloBala.setShader(&shaderIluminacion);
        balaCargada = !modeloBala.getMeshes().empty();
        std::cout << "[Proyectiles] Bala "
                  << (balaCargada ? "cargada" : "ERROR al importar") << ": "
                  << RUTA_BALA << '\n';
    } else {
        std::cerr << "[Proyectiles] No existe " << RUTA_BALA
                  << "; coloca bala.obj, bala.mtl y la textura JPG en models/Mariachi/.\n";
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
                      << " unidades; sistema de oleadas 3/5/7.\n";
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

    posicionInicialMariachi = mariachi.posicion;
    // Inicializacion de OpenAL al final de la carga; sin audio la partida continua.
    AudioEspacial::inicializar();
    // Iniciamos en un menu de texto; la primera oleada queda lista pero congelada.
    estadoPartida = EstadoPartida::MenuPrincipal;
    opcionMenu = 0;
    actualizarTituloPartida();

    // Genera automaticamente pasto fuera de la zona roja del blendmap.
    generarPastoDesdeBlendmap();

    // Camara de inspeccion temporal. Mira hacia el interior del cementerio.
    camara->setPosition(glm::vec3(0.0f, terreno.getHeightTerrain(0.0f, 25.0f) + 6.0f, 25.0f));
    std::cout << "[Mando Xbox] Stick izq: caminar; stick der: camara; LT: apuntar; RT: disparar balas; "
                 "LB/RB: zoom; View/Back: colisionadores; F8: leer ejes. "
                 "Teclado y raton siguen disponibles.\n";
    std::cout << "[Balas] Espacio/RT dispara un proyectil visible: "
                 << VIDA_INICIAL_MOMIA << " impactos por momia.\n";
    std::cout << "[IA] Las momias se levantan, persiguen, golpean y descuentan "
                 << DANO_PUNETAZO << " HP por golpe. B=Hit manual, N=Dying manual, R=reinicio.\n";
    std::cout << "[Oleadas] Tres rondas: 3, 5 y 7 momias. R reinicia desde la primera.\n";
    std::cout << "[Audio] WAV mono / sonido 3D: revolver, ataque y muerte de momias.\n";
    std::cout << "[Graficos] Cielo nocturno azul, iluminacion lunar fria; "
                 "neblina baja y shadow mapping 2048.\n"
                 "[Graficos] Cuatro luces puntuales calidas en cuatro velas (si el OBJ esta presente).\n";
    std::cout << "Controles: WASD (mariachi), clic izquierdo+arrastrar (camara), "
                 "F (camara libre/tercera persona), ESPACIO (disparo con bala), "
                 "K (muerte de prueba), R (reiniciar), H (ocultar mariachi), "
                 "7/8/9 (escala mariachi), rueda (zoom), J (invertir frente), G (lapidas), "
                 "V (pasto 3D), M (momias), 1 (menos tamano momias), "
                 "2 (mas tamano), 0 (restaurar), C (cajas de colision), "
                 "B (Hit momia), N (Death momia), R (reiniciar vida+momias), ESC (salir).\n";
    return true;
}

void configurarIluminacion() {
    shaderIluminacion.setVectorFloat3("viewPos", glm::value_ptr(posicionCamaraDibujo));
    // Niebla de ALTURA solo sobre la geometria; el skybox queda intacto.
    shaderIluminacion.setInt("usarNiebla", 1);
    shaderIluminacion.setFloat("nieblaInicio", NIEBLA_INICIO);
    shaderIluminacion.setFloat("nieblaFin", NIEBLA_FIN);
    shaderIluminacion.setFloat("nieblaIntensidad", NIEBLA_INTENSIDAD);
    shaderIluminacion.setFloat("nieblaAlturaBase", NIEBLA_ALTURA_BASE);
    shaderIluminacion.setFloat("nieblaAlturaTope", NIEBLA_ALTURA_TOPE);
    shaderIluminacion.setVectorFloat3("nieblaColor", glm::value_ptr(COLOR_BRUMA));
    shaderIluminacion.setInt("usarSombras", sombrasDisponibles ? 1 : 0);
    shaderIluminacion.setInt("shadowMap", 6);
    shaderIluminacion.setMatrix4("lightSpaceMatrix", 1, GL_FALSE,
                                 glm::value_ptr(matrizLuz));

    // Luz de luna azul fria y moderada: la geometria sigue legible.
    // Misma direccion que el mapa de sombras para no desalinearlo.
    // La iluminacion lunar y el shadow mapping mantienen su configuracion.
    shaderIluminacion.setVectorFloat3("directionalLight.light.ambient",
                                      0.115f, 0.14f, 0.20f);
    shaderIluminacion.setVectorFloat3("directionalLight.light.diffuse",
                                      0.48f, 0.58f, 0.75f);
    shaderIluminacion.setVectorFloat3("directionalLight.light.specular",
                                      0.16f, 0.21f, 0.30f);
    shaderIluminacion.setVectorFloat3("directionalLight.direction",
                                      glm::value_ptr(DIRECCION_LUZ_LUNAR));
    // Solo 4 luces puntuales de la practica multipleLights; la primera luz
    // es direccional y ya se encarga de las sombras del cementerio.
    shaderIluminacion.setInt("pointLightCount",
                              velaCargada ? static_cast<int>(POSICIONES_VELAS.size()) : 0);
    if (velaCargada) {
        for (size_t i = 0; i < POSICIONES_VELAS.size(); ++i) {
            const glm::vec3 luz = posicionFlamaVela(POSICIONES_VELAS[i]);
            const std::string prefijo = "pointLights[" + std::to_string(i) + "].";
            shaderIluminacion.setVectorFloat3(prefijo + "position", glm::value_ptr(luz));
            // Anaranjado visible sobre cera/tierra, no ilumina todo el mapa.
            shaderIluminacion.setVectorFloat3(prefijo + "light.ambient",
                                              0.012f, 0.005f, 0.001f);
            shaderIluminacion.setVectorFloat3(prefijo + "light.diffuse",
                                              1.22f, 0.63f, 0.22f);
            shaderIluminacion.setVectorFloat3(prefijo + "light.specular",
                                              0.48f, 0.27f, 0.10f);
            shaderIluminacion.setFloat(prefijo + "constant", 1.0f);
            shaderIluminacion.setFloat(prefijo + "linear", 0.14f);
            shaderIluminacion.setFloat(prefijo + "quadratic", 0.028f);
        }
    }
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

// Leemos los vertices y las caras reales del OBJ (una sola vez al iniciar).
// Con las caras casi verticales creamos una cuadricula de colision. Se
// evita que elementos como el porton desplacen artificialmente 4 cajas
// de perimetro hacia posiciones donde no existe un muro.
int indiceCeldaBarda(int x, int z) {
    if (x < 0 || z < 0 || x >= RESOLUCION_BARDA || z >= RESOLUCION_BARDA)
        return -1;
    return z * RESOLUCION_BARDA + x;
}
int coordenadaCeldaBarda(float x) {
    return static_cast<int>(std::floor((x + TAMANO_TERRENO * 0.5f) / TAMANO_CELDA_BARDA));
}
void marcarCeldaBarda(float x, float z, float minimoY, float maximoY) {
    const int ix = coordenadaCeldaBarda(x);
    const int iz = coordenadaCeldaBarda(z);
    const int i = indiceCeldaBarda(ix, iz);
    if (i < 0) return;
    auto& celda = celdasBarda[i];
    celda.ocupada = true;
    celda.minimoY = std::min(celda.minimoY, minimoY);
    celda.maximoY = std::max(celda.maximoY, maximoY);
}
void marcarAristaVertical(const glm::vec3& a, const glm::vec3& b,
                          float minimoY, float maximoY) {
    const glm::vec2 ini(a.x, a.z), fin(b.x, b.z);
    const float distancia = glm::distance(ini, fin);
    const int muestras = std::max(1, static_cast<int>(std::ceil(distancia / 0.45f)));
    for (int i = 0; i <= muestras; ++i) {
        const glm::vec2 p = glm::mix(ini, fin, static_cast<float>(i) / muestras);
        marcarCeldaBarda(p.x, p.y, minimoY, maximoY);
    }
}
void marcarTrianguloBarda(const glm::vec3& a, const glm::vec3& b,
                          const glm::vec3& c, int& carasVerticales) {
    const glm::vec3 normal = glm::cross(b - a, c - a);
    const float normalLongitud = glm::length(normal);
    if (normalLongitud < 1e-6f ||
        std::abs(normal.y) / normalLongitud > 0.72f) return;
    const float minimoY = std::min(a.y, std::min(b.y, c.y));
    const float maximoY = std::max(a.y, std::max(b.y, c.y));
    // Excluir pisos planos y bordes decorativos casi horizontales.
    if (maximoY - minimoY < 0.55f) return;
    ++carasVerticales;
    marcarAristaVertical(a, b, minimoY, maximoY);
    marcarAristaVertical(b, c, minimoY, maximoY);
    marcarAristaVertical(c, a, minimoY, maximoY);
}

void construirMapaGeometricoBarda() {
    colisionGeometriaBarda = false;
    celdasBarda.assign(RESOLUCION_BARDA * RESOLUCION_BARDA, CeldaBarda{});
    std::ifstream archivo(RUTA_BARDA);
    if (!archivo) {
        std::cerr << "[Barda] No se pudo leer el OBJ para colisiones.\n";
        return;
    }
    std::vector<glm::vec3> vertices;
    std::string linea;
    int carasVerticales = 0;
    const float baseY = terreno.getHeightTerrain(0.0f, 0.0f);
    while (std::getline(archivo, linea)) {
        if (linea.empty() || linea[0] == '#') continue;
        std::istringstream lector(linea);
        std::string tipo;
        lector >> tipo;
        if (tipo == "v") {
            glm::vec3 v(0.0f);
            if (lector >> v.x >> v.y >> v.z)
                vertices.emplace_back(v.x * 0.92f, baseY + v.y * 0.85f,
                                      v.z * 0.92f);
        } else if (tipo == "f") {
            std::vector<int> indices;
            std::string token;
            while (lector >> token) {
                const std::size_t fin = token.find('/');
                const std::string valor = token.substr(0, fin);
                const long num = std::strtol(valor.c_str(), nullptr, 10);
                const long indice = num > 0 ? num - 1 :
                                    num < 0 ? static_cast<long>(vertices.size()) + num : -1;
                if (indice >= 0 && indice < static_cast<long>(vertices.size()))
                    indices.push_back(static_cast<int>(indice));
            }
            for (std::size_t i = 1; i + 1 < indices.size(); ++i)
                marcarTrianguloBarda(vertices[indices[0]], vertices[indices[i]],
                    vertices[indices[i + 1]], carasVerticales);
        }
    }
    int ocupadas = 0;
    for (const auto& celda : celdasBarda)
        if (celda.ocupada) ++ocupadas;
    colisionGeometriaBarda = ocupadas >= 45;
    std::cout << "[Barda] Geometria: " << carasVerticales
              << " caras verticales, " << ocupadas
              << " celdas con colision; "
              << (colisionGeometriaBarda ? "ACTIVA" : "FALLBACK a OBB") << "\n";
}

// Prueba circulo contra celdas de pared (para personajes y proyectiles).
// Si 'altura' esta definida, limita la prueba a la altura real del muro
// (camara). En XZ se utiliza el mismo colisionador para el mariachi y momias.
bool chocaConGeometriaBarda(const glm::vec2& punto, float radio,
                            const float* altura = nullptr) {
    if (!colisionGeometriaBarda) return false;
    const int desdeX = std::max(0, coordenadaCeldaBarda(punto.x - radio) - 1);
    const int hastaX = std::min(RESOLUCION_BARDA - 1,
                                coordenadaCeldaBarda(punto.x + radio) + 1);
    const int desdeZ = std::max(0, coordenadaCeldaBarda(punto.y - radio) - 1);
    const int hastaZ = std::min(RESOLUCION_BARDA - 1,
                                coordenadaCeldaBarda(punto.y + radio) + 1);
    for (int z = desdeZ; z <= hastaZ; ++z) {
        for (int x = desdeX; x <= hastaX; ++x) {
            const CeldaBarda& celda = celdasBarda[z * RESOLUCION_BARDA + x];
            if (!celda.ocupada) continue;
            if (altura && (*altura < celda.minimoY - 1.5f ||
                           *altura > celda.maximoY + 1.5f)) continue;
            const float minX = x * TAMANO_CELDA_BARDA - TAMANO_TERRENO * 0.5f;
            const float minZ = z * TAMANO_CELDA_BARDA - TAMANO_TERRENO * 0.5f;
            const float px = glm::clamp(punto.x, minX, minX + TAMANO_CELDA_BARDA);
            const float pz = glm::clamp(punto.y, minZ, minZ + TAMANO_CELDA_BARDA);
            const glm::vec2 delta = punto - glm::vec2(px, pz);
            if (glm::dot(delta, delta) <= radio * radio) return true;
        }
    }
    return false;
}

void construirColisionadoresEscenario() {
    obstaculosEscenario.clear();
    if (bardaCargada) construirMapaGeometricoBarda();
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
    // Volumenes de camara: COPIAS de los obstaculos, con su altura visual real.
    // No se alteran las OBB que bloquean el desplazamiento del mariachi/momias.
    obstaculosCamara.clear();
    if (bardaCargada && obstaculosEscenario.size() >= 4) {
        const auto& aabb = barda.getAAbb();
        const float suelo = terreno.getHeightTerrain(0.0f, 0.0f);
        float yMin = suelo + std::min(aabb.mins.y, aabb.maxs.y) * 0.85f;
        float yMax = suelo + std::max(aabb.mins.y, aabb.maxs.y) * 0.85f;
        if (!std::isfinite(yMin) || !std::isfinite(yMax) ||
            yMax - yMin < 3.0f || yMax - yMin > 250.0f) {
            yMin = suelo;
            yMax = suelo + 30.0f;
        }
        for (size_t i = 0; i < 4; ++i) {
            AbstractModel::OBB muro = obstaculosEscenario[i].caja;
            muro.c.y = (yMin + yMax) * 0.5f;
            muro.e.y = (yMax - yMin) * 0.5f;
            obstaculosCamara.push_back({muro, false});
        }
    }
    for (size_t i = 0; i < decoraciones.size(); ++i) {
        const auto& sepultura = decoraciones[i];
        if (!decoracionCargada[sepultura.modelo]) continue;
        const auto& datos = datosModelos[sepultura.modelo];
        const float mult = sepultura.modelo == 0 ? MULTIPLICADOR_LAPIDAS_1
                         : sepultura.modelo == 1 ? MULTIPLICADOR_LAPIDAS_2
                         : sepultura.modelo == 2 ? MULTIPLICADOR_LAPIDAS_3
                                                 : MULTIPLICADOR_CRUCES;
        const float escala = datos.escalaBase * mult * sepultura.escalaExtra;
        const auto& cajaLocal = modelosDecoracion[sepultura.modelo].getAAbb();
        const float h = terreno.getHeightTerrain(sepultura.x, sepultura.z);
        const float y1 = h + (cajaLocal.mins.y - datos.puntoApoyo.y) * escala;
        const float y2 = h + (cajaLocal.maxs.y - datos.puntoApoyo.y) * escala;
        if (!std::isfinite(y1) || !std::isfinite(y2)) continue;
        AbstractModel::OBB caja = crearCajaSepultura(sepultura);
        caja.c.y = (y1 + y2) * 0.5f;
        caja.e.y = std::max(0.15f, std::abs(y2 - y1) * 0.5f);
        obstaculosCamara.push_back({caja, true});
    }
    std::cout << "[Colisiones] " << obstaculosEscenario.size()
              << " OBB para barda y tumbas. Pulsa C para visualizarlas.\n";
    std::cout << "[Camara] " << obstaculosCamara.size()
              << " volumenes contra oclusion de muros y tumbas.\n";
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
    if (chocaConGeometriaBarda(posicion, radio)) {
        if (obstaculoEncontrado) *obstaculoEncontrado = "Barda (geometria OBJ)";
        return true;
    }
    for (const auto& obstaculo : obstaculosEscenario) {
        // Si se construyo la colision geometrica, NO usar las cuatro OBB
        // genericas: no coinciden con los muros y podrian dejar pasar al jugador.
        if (!obstaculo.esSepultura && colisionGeometriaBarda) continue;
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

// Misma matriz usada al dibujar el mariachi. Se reutiliza para transformar
// la boca del canon a coordenadas del mundo sin offsets fijos al torso.
glm::mat4 matrizMundoMariachi(int clip) {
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
    return glm::scale(matriz, glm::vec3(escalaDelClip));
}

// Al disparar, se calcula el punto de salida DESDE el nodo animado del arma.
// Se conserva la direccion horizontal de apuntado de la camara y el emisor
// simple de proyectiles. El arma sigue a mixamorig:RightHand.
void emitirBalaMariachi() {
    if (!mariachiCargado || mariachi.muerto || !balaCargada) return;
    for (auto& bala : balas) {
        if (bala.activa) continue;

        // Shooting (clip 2) trae la malla del revolver. Gun2.003 es hija
        // de RightHand y su matriz se actualiza con la pose del clip.
        constexpr int CLIP_DISPARO = 2;
        constexpr int ANIMACION_DISPARO = 4;
        modelosMariachi[CLIP_DISPARO].setAnimationIndex(ANIMACION_DISPARO);
        const glm::mat4 matrizPersonaje = matrizMundoMariachi(CLIP_DISPARO);
        const float tAnimacion = relojAnimacionMariachi; // Misma pose que dibuja el revolver, incluso tras pausar.
        glm::vec3 salida(0.0f);
        const bool bocaEncontrada = modelosMariachi[CLIP_DISPARO].getGunMuzzlePosition(
            matrizPersonaje, tAnimacion, salida);
        if (!bocaEncontrada) {
            // Solo se usa si falta la malla Gun en el FBX.
            const glm::vec2 frente(-std::sin(anguloCamaraJuego),
                                     -std::cos(anguloCamaraJuego));
            const glm::vec2 derecha(std::cos(anguloCamaraJuego),
                                    -std::sin(anguloCamaraJuego));
            const glm::vec2 pos = mariachi.posicion + frente * 5.2f + derecha * 1.45f;
            salida = glm::vec3(pos.x,
                terreno.getHeightTerrain(mariachi.posicion.x, mariachi.posicion.y)
                     + ALTURA_OBJETIVO_MARIACHI * 0.56f,
                pos.y);
            static bool avisoMostrado = false;
            if (!avisoMostrado) {
                std::cerr << "[Bala] No se encontro Gun; usando punto provisional.\n";
                avisoMostrado = true;
            }
        }
        // +Z local es el frente del modelo; usar la orientacion del ARMA,
        // no directamente el angulo de la camara. La bala guarda esta
        // velocidad fija al nacer y continua recta aunque gire la vista.
        const float giro = glm::radians(mariachi.giroY + ajusteOrientacionMariachi);
        const glm::vec3 frenteArma(std::sin(giro), 0.0f, std::cos(giro));
        bala.posicion = salida;
        bala.velocidad = glm::normalize(frenteArma) * VELOCIDAD_BALA;
        bala.tiempoVida = VIDA_BALA_SEGUNDOS;
        bala.activa = true;
        // Posicion real del sonido: boca animada del revolver.
        AudioEspacial::disparar(salida);
        return;
    }
    // Si se ocupan todas las particulas, se omite este disparo.
}

// Comprobacion por segmentos cortos para que una bala rapida no atraviese
// tumba, barda ni momia entre dos fotogramas. Se reutilizan las OBB del curso
// mediante colisionaConEscenario, y una esfera sencilla para el cuerpo enemigo.
void actualizarBalas(float dt) {
    if (dt <= 0.0f) return;
    for (auto& bala : balas) {
        if (!bala.activa) continue;
        bala.tiempoVida -= dt;
        if (bala.tiempoVida <= 0.0f) {
            bala.activa = false;
            continue;
        }
        const glm::vec3 desde = bala.posicion;
        const glm::vec3 movimiento = bala.velocidad * dt;
        const int muestras = std::max(1, static_cast<int>(
                                   std::ceil(glm::length(movimiento) / 0.7f)));
        bool impacto = false;
        for (int k = 1; k <= muestras; ++k) {
            const glm::vec3 muestra = desde + movimiento *
                                  (static_cast<float>(k) / muestras);
            const glm::vec2 puntoXZ(muestra.x, muestra.z);
            // El suelo y las OBB del escenario detienen el proyectil.
            if (muestra.y <= terreno.getHeightTerrain(muestra.x, muestra.z) + 0.5f ||
                colisionaConEscenario(puntoXZ, RADIO_IMPACTO_BALA)) {
                impacto = true;
                break;
            }
            if (!momiaCargada || !mostrarMomias) continue;
            for (size_t i = 0; i < estadosMomias.size(); ++i) {
                auto& momia = estadosMomias[i];
                if (!momia.inicializada || momia.fase == FaseMomia::Morir) continue;
                const float h = terreno.getHeightTerrain(momia.posicion.x, momia.posicion.y);
                const glm::vec3 centro(momia.posicion.x,
                    h + ALTURA_OBJETIVO_MOMIA * 0.53f, momia.posicion.y);
                const float radio = std::max(4.0f,
                    6.2f * escalaMomia / std::max(escalaMomiaInicial, 0.0001f));
                if (glm::distance(muestra, centro) > radio + RADIO_IMPACTO_BALA)
                    continue;
                momia.vida = std::max(0, momia.vida - DANO_BALA);
                if (momia.vida <= 0) {
                    cambiarFaseMomia(momia, FaseMomia::Morir);
                    std::cout << "[Disparo] Momia " << i + 1 << " derrotada.\n";
                } else {
                    if (animacionExtraDisponible[2])
                        cambiarFaseMomia(momia, FaseMomia::Reaccionar);
                    std::cout << "[Disparo] Momia " << i + 1 << " vida: "
                              << momia.vida << "/" << VIDA_INICIAL_MOMIA << '\n';
                }
                impacto = true;
                break;
            }
            if (impacto) break;
        }
        if (impacto) bala.activa = false;
        else bala.posicion = desde + movimiento;
    }
}

void dibujarBalas() {
    if (!balaCargada) return;
    shaderIluminacion.setInt("usarBlendmap", 0);
    shaderIluminacion.setInt("texture1", 0);
    shaderIluminacion.setVectorFloat2("scaleUV", 0.0f, 0.0f);
    glActiveTexture(GL_TEXTURE0);
    glDisable(GL_CULL_FACE);
    for (const auto& bala : balas) {
        if (!bala.activa) continue;
        const glm::vec3 direccion = glm::normalize(bala.velocidad);
        // El OBJ es largo en X; girar su eje X a la direccion horizontal.
        const float giro = std::atan2(-direccion.z, direccion.x);
        glm::mat4 matriz(1.0f);
        matriz = glm::translate(matriz, bala.posicion);
        matriz = glm::rotate(matriz, giro, glm::vec3(0.0f, 1.0f, 0.0f));
        matriz = glm::scale(matriz, glm::vec3(ESCALA_MODELO_BALA));
        matriz = glm::translate(matriz, -CENTRO_OBJ_BALA);
        modeloBala.render(matriz);
    }
    glEnable(GL_CULL_FACE);
}

// Movimiento del jugador en XZ relativo a la camara de seguimiento.
// Avance separado en X y Z para permitir deslizarse junto a una tumba/muro.
void actualizarMariachi(float dt) {
    if (!mariachiCargado || dt <= 0.0f) return;
    if (estadoPartida == EstadoPartida::MenuPrincipal ||
        estadoPartida == EstadoPartida::Pausa ||
        estadoPartida == EstadoPartida::Victoria) return;
    if (mariachi.muerto) {
        mariachi.segundosMuerte += dt;
        mariachi.animacion = AnimacionMariachi::Death;
        return;
    }
    mariachi.segundosDisparo = std::max(0.0f, mariachi.segundosDisparo - dt);
    const bool gatillo = (glfwGetKey(ventana, GLFW_KEY_SPACE) == GLFW_PRESS ||
                          mandoXbox.gatilloDerecho);
    const bool disparoNuevo = gatillo && mariachiClipsCargados[
                           static_cast<int>(AnimacionMariachi::Shoot)] &&
                           mariachi.segundosDisparo <= 0.0f;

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
    // Durante el apuntado o disparo, orientar el torso/revolver hacia el frente de la
    // vista TPS. Asi la boca del arma y el proyectil apuntan en la misma
    // direccion; no se curva una bala existente al girar la camara.
    if (apuntando || gatillo || mariachi.segundosDisparo > 0.0f) {
        const glm::vec2 frente(-std::sin(anguloCamaraJuego),
                                -std::cos(anguloCamaraJuego));
        mariachi.giroY = glm::degrees(std::atan2(frente.x, frente.y))
                         - ajusteOrientacionMariachi;
    }
    if (disparoNuevo) {
        mariachi.segundosDisparo = TIEMPO_DISPARO_PRUEBA;
        emitirBalaMariachi();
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

    // Emplear la misma transformacion que utiliza la boca del canon.
    const glm::mat4 matriz = matrizMundoMariachi(clip);
    shaderIluminacion.setInt("usarBlendmap", 0);
    shaderIluminacion.setInt("texture1", 0);
    shaderIluminacion.setVectorFloat2("scaleUV", 0.0f, 0.0f);
    glActiveTexture(GL_TEXTURE0);
    glDisable(GL_CULL_FACE);
    if (mariachi.animacion == AnimacionMariachi::Death && mariachiClipsCargados[3])
        modelosMariachi[clip].renderAtTime(matriz, std::min(mariachi.segundosMuerte,
                                             DURACION_MUERTE_MARIACHI - 0.06f));
    else
        modelosMariachi[clip].renderAtTime(matriz, relojAnimacionMariachi);
    glEnable(GL_CULL_FACE);
}

// Interseccion de un segmento de camara con una OBB en 3D.
// Version SLAB del metodo visto en clase: se utiliza t en [0,1]
// y un radio pequeno para evitar que la camara atraviese la geometria.
bool interseccionCamaraOBB(const glm::vec3& origen,
                          const glm::vec3& destino,
                          const AbstractModel::OBB& caja,
                          float& entrada) {
    const glm::quat rotacionInversa = glm::inverse(caja.u);
    const glm::vec3 a = rotacionInversa * (origen - caja.c);
    const glm::vec3 b = rotacionInversa * (destino - caja.c);
    const glm::vec3 d = b - a;
    const glm::vec3 e = caja.e + glm::vec3(RADIO_CAMARA_COLISION);
    float tMin = 0.0f, tMax = 1.0f;
    for (int eje = 0; eje < 3; ++eje) {
        if (std::abs(d[eje]) < 0.00001f) {
            if (a[eje] < -e[eje] || a[eje] > e[eje]) return false;
        } else {
            float t1 = (-e[eje] - a[eje]) / d[eje];
            float t2 = ( e[eje] - a[eje]) / d[eje];
            if (t1 > t2) std::swap(t1, t2);
            tMin = std::max(tMin, t1);
            tMax = std::min(tMax, t2);
            if (tMin > tMax) return false;
        }
    }
    entrada = tMin;
    return true;
}

glm::mat4 calcularVistaActual() {
    if (!camaraSeguimiento || !mariachiCargado) {
        posicionCamaraDibujo = camara->getPosition();
        return camara->getViewMatrix();
    }
    const float h = terreno.getHeightTerrain(mariachi.posicion.x, mariachi.posicion.y);
    // Camara sobre el hombro DERECHO: personaje ligeramente a la izquierda
    // y la mirada concentrada en el area hacia la que apunta.
    const glm::vec3 pivote(mariachi.posicion.x,
                           h + ALTURA_OBJETIVO_MARIACHI * 0.64f,
                           mariachi.posicion.y);
    const glm::vec3 frente(-std::sin(anguloCamaraJuego), 0.0f,
                            -std::cos(anguloCamaraJuego));
    const glm::vec3 derecha(std::cos(anguloCamaraJuego), 0.0f,
                            -std::sin(anguloCamaraJuego));
    // Interpolar la ubicacion de la camara, no la del jugador: LT no teletransporta.
    const float distanciaActual = glm::mix(distanciaCamaraJuego,
                                            DISTANCIA_CAMARA_APUNTAR, mezclaApuntado);
    const float hombroActual = glm::mix(DESPLAZAMIENTO_HOMBRO,
                                         DESPLAZAMIENTO_HOMBRO_APUNTAR, mezclaApuntado);
    const float miraAdelante = glm::mix(DISTANCIA_MIRADA_ADELANTE,
                                          DISTANCIA_MIRADA_APUNTAR, mezclaApuntado);
    const glm::vec3 desplazamiento =
        -frente * (distanciaActual * std::cos(inclinacionCamaraJuego)) +
        glm::vec3(0.0f, std::sin(inclinacionCamaraJuego) * distanciaActual, 0.0f) +
        derecha * hombroActual;
    const glm::vec3 posicionDeseada = pivote + desplazamiento;
    const float longitud = glm::length(desplazamiento);
    float fraccionLibre = 1.0f;
    if (longitud > 0.01f) {
        // Colision de camara contra la MISMA geometria real del muro que
        // bloquea el movimiento del mariachi; no el AABB global del OBJ.
        if (colisionGeometriaBarda) {
            const int pasos = std::max(1, static_cast<int>(std::ceil(longitud / 0.55f)));
            for (int i = 1; i <= pasos; ++i) {
                const float t = static_cast<float>(i) / pasos;
                const glm::vec3 punto = glm::mix(pivote, posicionDeseada, t);
                if (chocaConGeometriaBarda(glm::vec2(punto.x, punto.z),
                                          RADIO_CAMARA_COLISION, &punto.y)) {
                    fraccionLibre = std::max(0.0f,
                        t - MARGEN_CAMARA_OBSTACULO / longitud);
                    break;
                }
            }
        }
        for (const auto& obstaculo : obstaculosCamara) {
            if (obstaculo.esSepultura && !mostrarLapidas) continue;
            if (!obstaculo.esSepultura && colisionGeometriaBarda) continue;
            float entrada = 0.0f;
            if (interseccionCamaraOBB(pivote, posicionDeseada,
                                     obstaculo.caja, entrada)) {
                fraccionLibre = std::min(fraccionLibre, std::max(0.0f,
                    entrada - MARGEN_CAMARA_OBSTACULO / longitud));
            }
        }
    }
    posicionCamaraDibujo = pivote + desplazamiento * fraccionLibre;
    if (glm::length(posicionCamaraDibujo - pivote) < 0.05f)
        posicionCamaraDibujo = pivote + glm::vec3(0.0f, 0.5f, 0.0f);
    // Mirar por delante del personaje, no solo a su espalda.
    const glm::vec3 puntoMira = pivote + frente * miraAdelante;
    return glm::lookAt(posicionCamaraDibujo, puntoMira,
                       glm::vec3(0.0f, 1.0f, 0.0f));
}

// Inicializar patrullas originales, ahora usadas como puntos de aparicion.
// Posiciones candidatas para 3, 5 y 7 enemigos. Se buscan lugares libres:
// no hay teletransporte sobre tumbas, muros, mariachi ni otras momias.
const std::array<glm::vec2,7> lugaresOleadas = {{
    {  0.0f,   8.0f}, {-58.0f, -12.0f}, { 57.0f, -28.0f},
    { -8.0f, -68.0f}, {-48.0f, 62.0f}, { 48.0f, 60.0f}, {-86.0f, 14.0f}
}};

bool lugarLibreParaMomia(const glm::vec2& candidato, int indice) {
    if (std::abs(candidato.x) > 120.0f || std::abs(candidato.y) > 120.0f)
        return false;
    if (colisionaConEscenario(candidato, radioMomiaActual())) return false;
    if (glm::distance(candidato,mariachi.posicion) < 22.0f) return false;
    for (int j=0; j<indice; ++j) {
        if (!estadosMomias[j].inicializada) continue;
        if (glm::distance(candidato,estadosMomias[j].posicion) <
            radioMomiaActual()*2.7f) return false;
    }
    return true;
}

void iniciarOleada(int nuevaOleada) {
    oleadaActual = glm::clamp(nuevaOleada,1,3);
    estadoPartida = EstadoPartida::Jugando;
    esperaOleada = 0.0f;
    for (auto& estado : estadosMomias) estado = EstadoMomia{};
    const int cantidad = MOMIAS_POR_OLEADA[oleadaActual-1];
    int creadas = 0;
    for (int i=0; i<cantidad; ++i) {
        const glm::vec2 base = lugaresOleadas[static_cast<size_t>(i)];
        glm::vec2 lugar = base;
        bool disponible = false;
        // Intento directo, despues anillos concentricos deterministas.
        for (int anillo=0; anillo<8 && !disponible; ++anillo) {
            const float radio = anillo==0 ? 0.0f : anillo*7.0f;
            for (int paso=0; paso<(anillo==0 ? 1 : 32); ++paso) {
                const float angulo = glm::two_pi<float>() * (paso/32.0f);
                const glm::vec2 candidato = base + radio *
                    glm::vec2(std::cos(angulo),std::sin(angulo));
                if (lugarLibreParaMomia(candidato,i)) {
                    lugar = candidato;
                    disponible = true;
                    break;
                }
            }
        }
        // Recorrido completo si la posicion preferida estaba obstruida.
        if (!disponible) for (int z=-110; z<=110 && !disponible; z+=10)
            for (int x=-110; x<=110; x+=10) {
                const glm::vec2 candidato(x,z);
                if (lugarLibreParaMomia(candidato,i)) {
                    lugar=candidato;
                    disponible=true;
                    break;
                }
            }
        if (!disponible) {
            std::cerr << "[Oleadas] No se encontro posicion libre para momia " << i+1 << '\n';
            continue;
        }
        auto& estado = estadosMomias[static_cast<size_t>(i)];
        estado.posicion = lugar;
        estado.giroY = glm::degrees(std::atan2(
            mariachi.posicion.x-lugar.x,mariachi.posicion.y-lugar.y));
        estado.inicializada = true;
        estado.vida = VIDA_INICIAL_MOMIA;
        estado.obstaculoAnterior = false;
        cambiarFaseMomia(estado,animacionExtraDisponible[0] ?
                         FaseMomia::Levantarse:FaseMomia::Perseguir);
        estado.tiempoFase = -0.33f*static_cast<float>(i);
        ++creadas;
    }
    std::cout << "[Oleadas] OLEADA " << oleadaActual << "/3. "
              << creadas << " momias activadas.\n";
    actualizarTituloPartida();
}

void inicializarEstadosMomias() {
    iniciarOleada(1);
}

void reiniciarPartidaCompleta() {
    if (!mariachiCargado) return;
    AudioEspacial::detenerTodo();
    mariachi = EstadoMariachi{};
    mariachi.posicion = posicionInicialMariachi;
    for (auto& bala : balas) bala = ParticulaBala{};
    relojAnimacionMariachi = 0.0f;
    mezclaApuntado = 0.0f;
    apuntando = false;
    anguloCamaraJuego = 0.0f;
    inclinacionCamaraJuego = glm::radians(12.0f);
    distanciaCamaraJuego = DISTANCIA_CAMARA_JUEGO;
    camaraSeguimiento = true;
    inicializarEstadosMomias(); // Cambia a Jugando y activa oleada 1.
    actualizarTituloPartida();
    std::cout << "[Juego] Nueva partida: 100 de vida y oleada 1.\n";
}

void mostrarMenuPrincipal() {
    AudioEspacial::detenerTodo();
    estadoPartida = EstadoPartida::MenuPrincipal;
    opcionMenu = 0;
    apuntando = false;
    actualizarTituloPartida();
}

void alternarPausa() {
    if (estadoPartida == EstadoPartida::Pausa) {
        AudioEspacial::reanudar();
        estadoPartida = faseAntesDePausa;
        opcionMenu = 0;
    } else if (estadoPartida == EstadoPartida::Jugando ||
               estadoPartida == EstadoPartida::Transicion) {
        faseAntesDePausa = estadoPartida;
        AudioEspacial::pausar();
        estadoPartida = EstadoPartida::Pausa;
        opcionMenu = 0;
        apuntando = false;
    }
    actualizarTituloPartida();
}

int cantidadOpcionesMenu() {
    switch (estadoPartida) {
        case EstadoPartida::MenuPrincipal: return 2; // Iniciar, salir.
        case EstadoPartida::Pausa: return 3;         // Seguir, reiniciar, menu.
        case EstadoPartida::Victoria:
        case EstadoPartida::Derrota: return 2;       // Reintentar, menu.
        default: return 0;
    }
}

void moverOpcionMenu(int movimiento) {
    const int total = cantidadOpcionesMenu();
    if (total <= 0) return;
    opcionMenu = (opcionMenu + movimiento + total) % total;
}

void confirmarOpcionMenu() {
    const EstadoPartida estado = estadoPartida;
    switch (estado) {
        case EstadoPartida::MenuPrincipal:
            if (opcionMenu == 0) reiniciarPartidaCompleta();
            else salir = true;
            break;
        case EstadoPartida::Pausa:
            if (opcionMenu == 0) alternarPausa();
            else if (opcionMenu == 1) reiniciarPartidaCompleta();
            else mostrarMenuPrincipal();
            break;
        case EstadoPartida::Victoria:
        case EstadoPartida::Derrota:
            if (opcionMenu == 0) reiniciarPartidaCompleta();
            else mostrarMenuPrincipal();
            break;
        default: break;
    }
}

// Mando Xbox: un evento por pulsacion, evitando repetir al mantener A o D-pad.
// START pausa/reanuda; A confirma; B cancela una pausa.
void procesarMandoMenus() {
    if (!mandoXbox.disponible) {
        botonInicioAnterior = botonAAnterior = botonBAnterior = false;
        direccionMenuAnterior = 0;
        return;
    }
    if (mandoXbox.botonInicio && !botonInicioAnterior) {
        alternarPausa();
    }
    const int direccion =
        (mandoXbox.crucetaArriba || mandoXbox.stickIzquierdo.y < -0.65f) ? -1 :
        (mandoXbox.crucetaAbajo || mandoXbox.stickIzquierdo.y > 0.65f) ? 1 : 0;
    if (direccion != 0 && direccionMenuAnterior == 0) moverOpcionMenu(direccion);
    if (mandoXbox.botonB && !botonBAnterior && estadoPartida == EstadoPartida::Pausa)
        alternarPausa();
    if (mandoXbox.botonA && !botonAAnterior) confirmarOpcionMenu();
    botonInicioAnterior = mandoXbox.botonInicio;
    botonAAnterior = mandoXbox.botonA;
    botonBAnterior = mandoXbox.botonB;
    direccionMenuAnterior = direccion;
}

// Una oleada termina cuando todas las momias fueron eliminadas.
// Esperamos a que acabe la ultima animacion de muerte antes de avanzar.
void actualizarOleadas(float dt) {
    if (!momiaCargada || !mariachiCargado || dt <= 0.0f) return;
    if (mariachi.muerto || mariachi.vida<=0) {
        if (estadoPartida != EstadoPartida::Derrota) {
            estadoPartida = EstadoPartida::Derrota;
            actualizarTituloPartida();
        }
        return;
    }
    if (estadoPartida == EstadoPartida::Victoria ||
        estadoPartida == EstadoPartida::Derrota) return;
    if (estadoPartida == EstadoPartida::Jugando && enemigosVivos()==0) {
        estadoPartida=EstadoPartida::Transicion;
        esperaOleada=PAUSA_ENTRE_OLEADAS;
        std::cout << "[Oleadas] Oleada " << oleadaActual << " superada.\n";
    }
    if (estadoPartida == EstadoPartida::Transicion) {
        esperaOleada-=dt;
        if (esperaOleada<=0.0f) {
            if (oleadaActual>=3) {
                estadoPartida=EstadoPartida::Victoria;
                opcionMenu = 0;
                actualizarTituloPartida();
                std::cout << "[Juego] Victoria: usa A para jugar de nuevo o volver al menu.\n";
            } else iniciarOleada(oleadaActual+1);
        }
    }
}

// Cada momia tiene su tiempo de clip independiente y comparte las mallas
// cargadas de cada animacion. No se mezclan modelos con esqueletos distintos.
void actualizarMomias(float dt) {
    if (!momiaCargada || !mostrarMomias || dt <= 0.0f ||
        estadoPartida == EstadoPartida::Victoria) return;
    for (size_t i = 0; i < estadosMomias.size(); ++i) {
        auto& estado = estadosMomias[i];
        if (!estado.inicializada) continue;
        // Se considera caminar solo si cambia su posicion en persecucion.
        estado.segundosSinAvanzar = std::min(1.0f, estado.segundosSinAvanzar + dt);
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
                    actualizarTituloPartida();
                    if (mariachi.vida == 0) {
                        mariachi.muerto = true;
                        mariachi.segundosMuerte = 0.0f;
                        mariachi.animacion = AnimacionMariachi::Death;
                        estadoPartida = EstadoPartida::Derrota;
                        opcionMenu = 0;
                        actualizarTituloPartida();
                        std::cout << "[Combate] Mariachi derrotado. Usa el menu para reintentar.\n";
                    }
                }
            }
            if (estado.tiempoFase >= DURACION_PUNCH - 0.05f) {
                const bool otroAtaque = distancia <= RANGO_ATAQUE_MOMIA && !mariachi.muerto;
                cambiarFaseMomia(estado, otroAtaque ? FaseMomia::Atacar : FaseMomia::Perseguir);
                if (otroAtaque) AudioEspacial::atacar(i, estado.posicion);
            }
            continue;
        }

        if (distancia <= RANGO_ATAQUE_MOMIA && animacionExtraDisponible[1]) {
            cambiarFaseMomia(estado, FaseMomia::Atacar);
            AudioEspacial::atacar(i, estado.posicion);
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
            estado.segundosSinAvanzar = 0.0f;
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
            estado.segundosSinAvanzar = 0.0f;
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
    // Mostrar puntos de la geometria real del muro (muestra ligera).
    if (colisionGeometriaBarda) {
        int dibujadas = 0;
        for (int z = 0; z < RESOLUCION_BARDA && dibujadas < 500; z += 2) {
            for (int x = 0; x < RESOLUCION_BARDA && dibujadas < 500; x += 2) {
                const auto& celda = celdasBarda[z * RESOLUCION_BARDA + x];
                if (!celda.ocupada) continue;
                const float px = x * TAMANO_CELDA_BARDA - TAMANO_TERRENO * 0.5f
                                  + TAMANO_CELDA_BARDA * 0.5f;
                const float pz = z * TAMANO_CELDA_BARDA - TAMANO_TERRENO * 0.5f
                                  + TAMANO_CELDA_BARDA * 0.5f;
                glm::mat4 m(1.0f);
                m = glm::translate(m, glm::vec3(px,
                    terreno.getHeightTerrain(px, pz) + 1.0f, pz));
                m = glm::scale(m, glm::vec3(TAMANO_CELDA_BARDA * 2.0f,
                                           2.0f, TAMANO_CELDA_BARDA * 2.0f));
                cajaColision.enableWireMode();
                cajaColision.render(m);
                ++dibujadas;
            }
        }
    }
    for (const auto& obstaculo : obstaculosEscenario) {
        if (!obstaculo.esSepultura && colisionGeometriaBarda) continue;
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

// Un mismo modelo de cera y flama se dibuja en las cuatro zonas.
// Cada instancia se apoya en la altura REAL del terreno y usa el mismo
// material OBJ/MTL, sin colisiones artificiales que bloqueen al jugador.
void dibujarVelas() {
    if (!velaCargada) return;
    shaderIluminacion.setInt("usarBlendmap", 0);
    shaderIluminacion.setVectorFloat2("scaleUV", 0.0f, 0.0f);
    shaderIluminacion.setInt("texture1", 0);
    glActiveTexture(GL_TEXTURE0);
    glDisable(GL_CULL_FACE);  // Llama de doble cara del OBJ.
    glEnable(GL_BLEND);      // Flama_Base_Color.png contiene alfa.
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (size_t i = 0; i < POSICIONES_VELAS.size(); ++i) {
        const glm::vec2& p = POSICIONES_VELAS[i];
        const float y = terreno.getHeightTerrain(p.x, p.y);
        glm::mat4 matriz(1.0f);
        matriz = glm::translate(matriz, glm::vec3(p.x, y, p.y));
        matriz = glm::rotate(matriz, glm::radians(static_cast<float>(i * 43)),
                             glm::vec3(0.0f, 1.0f, 0.0f));
        matriz = glm::scale(matriz, glm::vec3(ESCALA_VELA));
        matriz = glm::translate(matriz, -APOYO_VELA);
        modeloVela.render(matriz);
    }
    glDisable(GL_BLEND);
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

    // Se dibujan antes del pasto translucido, preservando la profundidad.
    dibujarVelas();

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
    // El nuevo cubemap ya contiene los colores nocturnos originales.
    // La niebla sigue concentrada en el suelo y NO se aplica al cielo.
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, texturaSkybox);
    esferaSkybox.render();
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    glCullFace(GL_BACK);
    glDepthFunc(GL_LESS);
}

// Un solo pase de profundidad por frame. No cargamos modelos adicionales ni
// modificamos CGALib: cambiamos temporalmente el shader de los objetos.
void establecerShaderSombras(Shader* shader) {
    terreno.setShader(shader);
    if (bardaCargada) barda.setShader(shader);
    for (size_t i = 0; i < modelosDecoracion.size(); ++i)
        if (decoracionCargada[i]) modelosDecoracion[i].setShader(shader);
    if (momiaCargada) modeloMomia.setShader(shader);
    for (size_t i = 0; i < animacionesExtraMomia.size(); ++i)
        if (animacionExtraDisponible[i]) animacionesExtraMomia[i].setShader(shader);
    for (size_t i = 0; i < modelosMariachi.size(); ++i)
        if (mariachiClipsCargados[i]) modelosMariachi[i].setShader(shader);
}

void dibujarMapaSombras() {
    if (!sombrasDisponibles) return;
    glBindFramebuffer(GL_FRAMEBUFFER, framebufferSombras);
    glViewport(0, 0, RESOLUCION_SOMBRAS, RESOLUCION_SOMBRAS);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.1f, 2.0f);

    establecerShaderSombras(&shaderProfundidad);
    shaderProfundidad.setMatrix4("lightSpaceMatrix", 1, GL_FALSE,
                                 glm::value_ptr(matrizLuz));
    shaderProfundidad.setInt("numBones", 0);
    shaderProfundidad.setVectorFloat2("scaleUV", 0.0f, 0.0f);
    terreno.render();
    dibujarBarda();
    // Las lapidas y cruces generan sombras; omitimos pasto alfa para preservar FPS.
    if (mostrarLapidas) {
        for (const auto& instancia : decoraciones)
            if (instancia.modelo != 4) dibujarModeloDecorativo(instancia);
    }
    dibujarMomias();
    dibujarMariachi();
    // Diagnostico una sola vez: la textura de profundidad debe contener
    // valores menores que 1.0; si no, no se esta generando shadow mapping.
    static bool diagnosticoRealizado = false;
    if (!diagnosticoRealizado) {
        diagnosticoRealizado = true;
        constexpr int MUESTRA = 64;
        std::array<float, MUESTRA * MUESTRA> valores{};
        glReadPixels((RESOLUCION_SOMBRAS - MUESTRA) / 2,
                     (RESOLUCION_SOMBRAS - MUESTRA) / 2,
                     MUESTRA, MUESTRA, GL_DEPTH_COMPONENT, GL_FLOAT,
                     valores.data());
        const auto minimo = *std::min_element(valores.begin(), valores.end());
        const auto maximo = *std::max_element(valores.begin(), valores.end());
        if (minimo >= 0.99999f) {
            std::cerr << "[Shadow mapping] AVISO: el centro del mapa de profundidad "
                         "parece vacio (1.0). Revisa el pase de profundidad.\n";
        } else {
            std::cout << "[Shadow mapping] Profundidad capturada: min=" << minimo
                      << " max=" << maximo << ".\n";
        }
        const GLenum errorGL = glGetError();
        if (errorGL != GL_NO_ERROR)
            std::cerr << "[Shadow mapping] Error OpenGL: " << errorGL << '\n';
    }
    establecerShaderSombras(&shaderIluminacion);

    glDisable(GL_POLYGON_OFFSET_FILL);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, anchoActual, altoActual);
}

void dibujarEscena() {
    // GLFW puede reportar alto/ancho cero al minimizar: evita aspect ratio invalido.
    if (anchoActual <= 0 || altoActual <= 0) return;
    // El mapa de profundidad usa la misma geometria/pose que la escena normal.
    dibujarMapaSombras();
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // Texture units 0..5 ya son usadas por los modelos y el blendmap.
    // La unidad 6 queda reservada para la textura de sombras.
    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_2D, sombrasDisponibles ? texturaProfundidadSombras : 0);
    glActiveTexture(GL_TEXTURE0);
    const float aspecto = static_cast<float>(anchoActual) / static_cast<float>(altoActual);
    const float fov = glm::mix(CAMPO_VISION_NORMAL, CAMPO_VISION_APUNTAR,
                                mezclaApuntado);
    const glm::mat4 proyeccion = glm::perspective(glm::radians(fov), aspecto,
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
    dibujarBalas();
    dibujarDecoracion();
    dibujarColisionadores(vista, proyeccion);
    dibujarSkybox();
    // HUD al final, siempre delante de la escena 3D.
    dibujarHUDVida();
}

void liberarRecursos() {
    // Liberar OpenAL antes de salir, sin depender del contexto de OpenGL.
    AudioEspacial::liberar();
    if (!ventana) return;
    if (bardaCargada) barda.destroy();
    if (velaCargada) modeloVela.destroy();
    if (balaCargada) modeloBala.destroy();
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
    shaderProfundidad.destroy();
    if (texturaProfundidadSombras) glDeleteTextures(1, &texturaProfundidadSombras);
    if (framebufferSombras) glDeleteFramebuffers(1, &framebufferSombras);
    shaderSkybox.destroy();
    shaderIluminacion.destroy();
    const GLuint texturas[] = {blendmapID, tierraSecaID, sueloRocaID, pastoSecoID, tierraRemovidaID};
    glDeleteTextures(5, texturas);
    glDeleteTextures(1, &texturaSkybox);
    if (hudTexturaFondo) glDeleteTextures(1, &hudTexturaFondo);
    if (hudTexturaRelleno) glDeleteTextures(1, &hudTexturaRelleno);
    if (hudVBO) glDeleteBuffers(1, &hudVBO);
    if (hudVAO) glDeleteVertexArrays(1, &hudVAO);
    if (hudVBOTexto) glDeleteBuffers(1, &hudVBOTexto);
    if (hudVAOTexto) glDeleteVertexArrays(1, &hudVAOTexto);
    if (hudTexturaBlanca) glDeleteTextures(1, &hudTexturaBlanca);
    if (hudPrograma) glDeleteProgram(hudPrograma);
    glfwDestroyWindow(ventana);
    ventana = nullptr;
    glfwTerminate();
}
} // namespace

int main() {
    if (!inicializar()) return 1;
    double tiempoAnterior = glfwGetTime();
    double inicioMedicionFPS = tiempoAnterior;
    int cuadrosMedidos = 0;
    double inicioMedicionHUD = tiempoAnterior;
    int cuadrosHUD = 0;
    constexpr double DURACION_MINIMA_CUADRO = 1.0 / 60.0;
    while (!salir && !glfwWindowShouldClose(ventana)) {
        const double inicioCuadro = glfwGetTime();
        const double ahora = inicioCuadro;
        deltaTime = static_cast<float>(ahora - tiempoAnterior);
        tiempoAnterior = ahora;
        if (deltaTime > 0.05f) deltaTime = 0.05f;

        glfwPollEvents();
        leerMandoXbox();  // Detecta incluso si se conecta despues de iniciar.
        procesarMandoMenus();
        // Solo calculamos movimiento, tiros, IA y fisica si hay partida activa.
        const bool partidaActiva = estadoPartida == EstadoPartida::Jugando ||
                                   estadoPartida == EstadoPartida::Transicion;
        // Modo apuntado: solo mientras se mantiene LT, o clic derecho sin mando.
        // No altera la direccion de balas ya emitidas ni la posicion del mariachi.
        apuntando = partidaActiva && camaraSeguimiento && mariachiCargado && !mariachi.muerto &&
            (mandoXbox.gatilloIzquierdo ||
             glfwGetMouseButton(ventana, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS);
        const float objetivo = apuntando ? 1.0f : 0.0f;
        const float rapidez = 1.0f - std::exp(-VELOCIDAD_TRANSICION_APUNTADO * (partidaActiva ? deltaTime : 0.0f));
        mezclaApuntado = glm::mix(mezclaApuntado, objetivo, rapidez);
        if (std::abs(mezclaApuntado - objetivo) < 0.001f)
            mezclaApuntado = objetivo;
        if (partidaActiva &&
            glfwGetMouseButton(ventana, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS &&
            camaraSeguimiento && mariachiCargado) {
            anguloCamaraJuego += desplazamientoX * 0.006f;
            inclinacionCamaraJuego = glm::clamp(
                inclinacionCamaraJuego - desplazamientoY * 0.003f,
                glm::radians(-8.0f), glm::radians(56.0f));
        }
        if (partidaActiva && camaraSeguimiento && mariachiCargado && mandoXbox.disponible) {
            // Camara en tercera persona, independiente del stick izquierdo.
            // Movimiento suave e independiente de la cantidad de FPS.
            anguloCamaraJuego += mandoXbox.stickDerecho.x *
                                 SENSIBILIDAD_CAMARA_XBOX_X * deltaTime;
            inclinacionCamaraJuego = glm::clamp(
                inclinacionCamaraJuego - mandoXbox.stickDerecho.y *
                                         SENSIBILIDAD_CAMARA_XBOX_Y * deltaTime,
                glm::radians(-8.0f), glm::radians(56.0f));
            // Botones LB/RB: zoom suave opcional.
            const float zoom = (mandoXbox.botonRB ? 1.0f : 0.0f) -
                               (mandoXbox.botonLB ? 1.0f : 0.0f);
            distanciaCamaraJuego = glm::clamp(
                distanciaCamaraJuego + zoom * ZOOM_MANDO_POR_SEGUNDO * deltaTime,
                DISTANCIA_CAMARA_MIN, DISTANCIA_CAMARA_MAX);
        }
        if (partidaActiva && camaraSeguimiento && mariachiCargado) {
            actualizarMariachi(deltaTime);
        } else if (partidaActiva) {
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
        // Si la camara esta libre, W/A/S/D la desplazan, el personaje se queda quieto.
        } 
        desplazamientoX = 0.0f;
        desplazamientoY = 0.0f;

        if (partidaActiva) {
            relojAnimacionMariachi += deltaTime;
            actualizarMomias(deltaTime);
            actualizarBalas(deltaTime);
            actualizarOleadas(deltaTime);
        } else if (estadoPartida == EstadoPartida::Derrota && mariachi.muerto) {
            // Completar visualmente la muerte, sin seguir moviendo enemigos ni balas.
            mariachi.segundosMuerte = std::min(DURACION_MUERTE_MARIACHI,
                                               mariachi.segundosMuerte + deltaTime);
        }
        // Oido 3D: se actualiza tras mover al jugador y las momias.
        AudioEspacial::actualizar();
        TimeManager::Instance().CalculateFrameRate(false);
        dibujarEscena();
        glfwSwapBuffers(ventana);
        // Limitar a 60 FPS
        // Conservamos glfwSwapInterval(1) para evitar tearing.
        const double duracion = glfwGetTime() - inicioCuadro;
        if (duracion < DURACION_MINIMA_CUADRO) {
            std::this_thread::sleep_for(
                std::chrono::duration<double>(DURACION_MINIMA_CUADRO - duracion));
        }
        ++cuadrosMedidos;
        ++cuadrosHUD;
        const double fin = glfwGetTime();
        // El contador visible se promedia cada segundo incluyendo VSync/limite a 60.
        const double intervaloHUD = fin - inicioMedicionHUD;
        if (intervaloHUD >= 1.0) {
            fpsMostrados = static_cast<int>(std::lround(cuadrosHUD / intervaloHUD));
            cuadrosHUD = 0;
            inicioMedicionHUD = fin;
        }
        const double intervalo = fin - inicioMedicionFPS;
        if (intervalo >= 5.0) {
            const float fps = static_cast<float>(cuadrosMedidos / intervalo);
            std::cout << "[FPS] " << fps
                      << " | Niebla: ON"
                      << " | Sombras: " << (sombrasDisponibles ? "ON" : "ERROR FBO")
                      << (fps < 30.0f ? " | AVISO: menos de 30 FPS" : "") << '\n';
            cuadrosMedidos = 0;
            inicioMedicionFPS = fin;
        }
    }
    liberarRecursos();
    return 0;
}
