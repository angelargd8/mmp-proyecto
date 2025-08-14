// ================== Simulación de tráfico  ==================
// secuencial - este no tiene nada de paralelismo
//1 Y 2 inicializar los datos
/*iniciar los datos necesarios para la simulacion, configuracion inicial de los 
vehiculos y la ocnfiguracion de los semaforos
accione: 
crear un conjunto de vehiculos configurar el estado iniical de los semaforos
*/

// 3. implementar el comportamiento de los semaforos:
/*
logica de cambiar los estados periodicamente
acciones: crear una funcion para manejar el cambio de estados de los semaforos, 
usar paralelismo para manejar los cambios en multiples semaforos simultaneamente
*/

//4. implementar el comportamiento de los vehiculos
/*
acciones: crear una funcion para mover los vehiculos, usar paralelismo para manejar el movimiento de los multiples vehiculos simultaneamente
*/

//5. simulacion del ciclo del semaforo
/*
simular el ciclo de los semaforos y el movimiento de los vehiculos en cada ciclo
acciones: implementar un bucle principal que controle al simulacion, en cada iteracion del bucle actualizar los datos el estado de los semaforos y mover los vehiculos
*/

//6. ajustar dinamicasmente el numero de hilos
/*
con paralelismo dinamico ajustr el numero de hilos segun la cantidad de vehiculos y el estado de simulacion
acciones: habilitar el ajuste dinamico del numero de hilos y ajustar el numero de hilos segun la carga de trabajo en cada iteracion del bucle
*/

//7.probar y optimizar la simulacion
/* probar la simulacion 
acciones: hacer pruebas con diferentes configuracoines de semaforos y vehiculos, optimizar el uso de recursos y el rendimiento de la simulacion
*/


// librerias
#include <stdio.h>
#include <stdlib.h>
#include <omp.h>
#include <locale.h> //este es para los emojis que puse xd

//tamanios y valores fijos:
#define MAX_TICKS 13
#define FILAS 8
#define COLUMNAS 10
#define N_AUTOS 6

// ---------- Tipos ----------
typedef enum {
    CEL_CALLE = 0,
    CEL_BANQUETA,
    CEL_EDIFICIO,
    CEL_SEMAFORO
} TipoCelda;

typedef enum {
    ROJO=0,
    VERDE=1,
    AMARILLO=2
} Luz;

typedef struct {
    Luz luz;   // luz que se muestra en el mapa
} Semaforo;

typedef enum { ESPERAR=0, MOVER=1 } Accion;

typedef struct {
    const char* marca;
    const char* color;
    int fila, col;
    // dirección: vertical (dx=1,dy=0), horizontal (dx=0,dy=1)
    int dx, dy;
    Accion accion;
} Auto;

typedef struct {
    TipoCelda tipo;
    Semaforo* sem;
    Auto* autoPtr;
} Celda;

// ---------- Máquina de estados del cruce ----------
typedef enum { F_V_GREEN, F_V_YELLOW, F_H_GREEN, F_H_YELLOW } FaseInterseccion;

const int TickVg = 4;  // verde vertical
const int TickVy = 2;  // amarillo vertical
const int TickHg = 4;  // verde horizontal
const int TickHy = 2;  // amarillo horizontal

// Controlador coordinado (doble buffer de luces)
typedef struct {
    FaseInterseccion fase;  // estado actual
    int contador;           // ticks restantes de la fase actual
    Luz luzV;               // luz ACTUAL vertical
    Luz luzH;               // luz ACTUAL horizontal
} CtrlCruce;

// ================= Utilidades de grilla =================
Celda** crearMatriz(int filas, int cols){
    Celda** mapa = (Celda**)malloc(filas*sizeof(Celda*));
    for(int i=0;i<filas;i++){
        mapa[i] = (Celda*)malloc(cols*sizeof(Celda));
        for(int j=0;j<cols;j++){
            mapa[i][j].tipo = CEL_EDIFICIO;
            mapa[i][j].sem = NULL;
            mapa[i][j].autoPtr = NULL;
        }
    }
    return mapa;
}

void imprimir(Celda** mapa){
    for(int i=0;i<FILAS;i++){
        for(int j=0;j<COLUMNAS;j++){
            const char* simbolo = "?";
            if (mapa[i][j].autoPtr) simbolo = "🚗";
            else {
                switch (mapa[i][j].tipo){
                    case CEL_EDIFICIO: simbolo = "🏢"; break;
                    case CEL_BANQUETA: simbolo = "⬜"; break;
                    case CEL_CALLE:    simbolo = "⬛"; break;
                    case CEL_SEMAFORO:
                        if (!mapa[i][j].sem) simbolo = "🚦";
                        else if (mapa[i][j].sem->luz == VERDE) simbolo = "🟢";
                        else if (mapa[i][j].sem->luz == AMARILLO) simbolo = "🟡";
                        else simbolo = "🔴";
                        break;
                }
            }
            printf("%s ", simbolo);
        }
        printf("\n");
    }
    printf("\n");
}

void generar_layout(Celda** mapa){
    // avenida vertical: columnas 4 y 5
    for(int i=0;i<FILAS;i++){
        mapa[i][4].tipo = CEL_CALLE;
        mapa[i][5].tipo = CEL_CALLE;
    }
    // calles horizontales: filas 3 y 4
    for(int j=0;j<COLUMNAS;j++){
        mapa[3][j].tipo = CEL_CALLE;
        mapa[4][j].tipo = CEL_CALLE;
    }
    // banquetas alrededor de las calles
    int di[4]={-1,1,0,0}, dj[4]={0,0,-1,1};
    for(int i=0;i<FILAS;i++){
        for(int j=0;j<COLUMNAS;j++){
            if(mapa[i][j].tipo==CEL_CALLE){
                for(int k=0;k<4;k++){
                    int ni=i+di[k], nj=j+dj[k];
                    if(ni>=0 && ni<FILAS && nj>=0 && nj<COLUMNAS){
                        if(mapa[ni][nj].tipo==CEL_EDIFICIO){
                            mapa[ni][nj].tipo = CEL_BANQUETA;
                        }
                    }
                }
            }
        }
    }
}

// ================= Semáforos =================
Semaforo* crearSemaforo(Luz luzInicial){
    Semaforo* s = (Semaforo*)malloc(sizeof(Semaforo));
    s->luz = luzInicial;
    return s;
}

// (2,6) -> vertical ; (5,6) -> horizontal
void poner_semaforos(Celda** mapa){
    int coords[][2] = { {2,6}, {5,6} };
    for(size_t k=0;k<sizeof(coords)/sizeof(coords[0]);k++){
        int i=coords[k][0], j=coords[k][1];
        mapa[i][j].tipo = CEL_SEMAFORO;
        mapa[i][j].sem = crearSemaforo(ROJO); // se sobreescribe por el controlador
    }
}

// aplica luces actuales del controlador al mapa (commit)
static inline void aplicar_luces(Celda** mapa, Luz v, Luz h){
    if (mapa[2][6].tipo==CEL_SEMAFORO && mapa[2][6].sem) mapa[2][6].sem->luz = v;
    if (mapa[5][6].tipo==CEL_SEMAFORO && mapa[5][6].sem) mapa[5][6].sem->luz = h;
}

// inicializa controlador y aplica luces iniciales
void cruce_init(CtrlCruce* c, Celda** mapa){
    c->fase = F_V_GREEN;
    c->contador = TickVg;
    c->luzV = VERDE;
    c->luzH = ROJO;
    aplicar_luces(mapa, c->luzV, c->luzH);
}

// calcula el siguiente estado/luces (NO toca el mapa)
void cruce_compute_next(const CtrlCruce* c,
                        Luz* nextV, Luz* nextH,
                        FaseInterseccion* nextFase, int* nextCont)
{
    FaseInterseccion f = c->fase;
    int cont = c->contador - 1;

    if (cont <= 0){
        switch(f){
            case F_V_GREEN:  f = F_V_YELLOW;  cont = TickVy; break;
            case F_V_YELLOW: f = F_H_GREEN;   cont = TickHg; break;
            case F_H_GREEN:  f = F_H_YELLOW;  cont = TickHy; break;
            case F_H_YELLOW: f = F_V_GREEN;   cont = TickVg; break;
        }
    }

    Luz v,h;
    switch(f){
        case F_V_GREEN:   v=VERDE;    h=ROJO;     break;
        case F_V_YELLOW:  v=AMARILLO; h=ROJO;     break;
        case F_H_GREEN:   v=ROJO;     h=VERDE;    break;
        case F_H_YELLOW:  v=ROJO;     h=AMARILLO; break;
    }

    *nextV = v; *nextH = h;
    *nextFase = f; *nextCont = cont;
}

// actualiza controlador y mapa con luces "next" (commit)
void cruce_commit(CtrlCruce* c, Celda** mapa,
                  Luz nextV, Luz nextH,
                  FaseInterseccion nextFase, int nextCont)
{
    c->luzV = nextV; c->luzH = nextH;
    c->fase = nextFase; c->contador = nextCont;
    aplicar_luces(mapa, c->luzV, c->luzH);
}

// ================= Intersección =================
int es_centro_cruce(int i, int j){
    return ( (i==3||i==4) && (j==4||j==5) );
}
int es_aprox_vertical(int i, int j){   // antes de entrar al centro desde el norte
    return (i==2 && (j==4 || j==5));
}
int es_aprox_horizontal(int i, int j){ // antes de entrar al centro desde el oeste
    return (j==3 && (i==3 || i==4));
}

// ================= Autos =================
int es_calle_libre(Celda** mapa, int i, int j){
    return (i>=0 && i<FILAS && j>=0 && j<COLUMNAS &&
            mapa[i][j].tipo==CEL_CALLE && mapa[i][j].autoPtr==NULL);
}

void colocar_autos_random(Celda** mapa, Auto* autos, int n){
    int colocados = 0;

    //coordenadas en las que no queremos que se generen los autos
    int coords[][2] = {
        {3,6},{3,7},{3,8},{3,9},
        {4,6},{4,7},{4,8},{4,9},
        {5,4},{5,5},
        {6,4},{6,5},
        {7,4},{7,5},
    };
    while(colocados < n){
        int i = rand() % FILAS;
        int j = rand() % COLUMNAS;

        // evitar spawnear en el centro del cruce
        if (es_centro_cruce(i,j)) continue;

        //evitar que sea en las coordenadas en las que no queremos que se generen los autos
        // Verificar si la celda esta prohibida
        int prohibido = 0;
        int num_prohibidas = sizeof(coords) / sizeof(coords[0]);
        for (int k = 0; k < num_prohibidas; k++) {
            if (i == coords[k][0] && j == coords[k][1]) {
                prohibido = 1;
                break;
            }
        }

        //colocar los autos en la calle
        if (es_calle_libre(mapa, i, j) && !prohibido) {
            autos[colocados].fila=i; autos[colocados].col=j;
            // direcciones de un solo sentido (vertical baja / horizontal derecha)
            if(j==4 || j==5){ 
                autos[colocados].dx=1; autos[colocados].dy=0; 
            }  // vertical
            else {
                autos[colocados].dx=0; autos[colocados].dy=1; 
            }  // horizontal

            autos[colocados].accion=ESPERAR;
            // autos[colocados].vivo=1;
            mapa[i][j].autoPtr = &autos[colocados];
            colocados++;
        }
    }
}

// Reglas de paso:
// - Si ya estás en del centro del cruce, deja salir
// - Si vas a entrar al centro del cruce, consulta el semáforo correspondiente:
//     vertical -> (2,6)
//     horizontal -> (5,6)
//   rojo: no pasa. verder: pasa. amarillo: pasa solo si vienes de su celda de aproximacion
int es_transitable(Celda** mapa, Auto* carro, int ni, int nj, int ci, int cj){
    if (ni < 0 || ni >= FILAS || nj < 0 || nj >= COLUMNAS) return 0;

    // ya dentro del cruce: deja salir si la salida está libre
    if (es_centro_cruce(ci, cj)){
        return (mapa[ni][nj].tipo == CEL_CALLE && mapa[ni][nj].autoPtr == NULL);
    }

    // va a entrar al centro del cruce
    if (mapa[ni][nj].tipo == CEL_CALLE && es_centro_cruce(ni, nj)) {
        Semaforo* s = NULL;
        if (carro->dx != 0) { // vertical
            if (mapa[2][6].tipo == CEL_SEMAFORO) s = mapa[2][6].sem;
        } else if (carro->dy != 0) {  // horizontal
            if (mapa[5][6].tipo == CEL_SEMAFORO) s = mapa[5][6].sem;
        }
        if (s){
            if (s->luz == ROJO) return 0;
            if (s->luz == VERDE) return (mapa[ni][nj].autoPtr==NULL);
            // amarillo: solo si viene de la celda de aproximación
            if (s->luz == AMARILLO){
                int ok = (carro->dx!=0) ? es_aprox_vertical(ci,cj) : es_aprox_horizontal(ci,cj);
                return ok && (mapa[ni][nj].autoPtr==NULL);
            }
        }
        return 0;
    }

    // el resto de casos, moverse a calle libre
    return (mapa[ni][nj].tipo == CEL_CALLE && mapa[ni][nj].autoPtr == NULL);
}

void mover_autos(Celda** mapa, Auto* autos, int n){

    for(int k=0;k<n;k++){
        // if(!autos[k].vivo) continue;
        //posicion actual del auto
        int i=autos[k].fila, j=autos[k].col;
        //posiciones isguientes del auto
        int ni = i + autos[k].dx;
        int nj = j + autos[k].dy;
        // Verificar si la celda destino es transitable
        // ni, nj -> coordenadas siguientes
        // ci, cj -? coordenadas actuales
        if(es_transitable(mapa, &autos[k], ni, nj, i, j)){
            //aqui pragma omp critical lo que hace es asegurar que solo 1 hilo mueva el auto
            
            if(mapa[i][j].autoPtr == &autos[k] && mapa[ni][nj].autoPtr==NULL){
                mapa[i][j].autoPtr = NULL;
                mapa[ni][nj].autoPtr = &autos[k];
                autos[k].fila = ni; autos[k].col = nj;
            }
            
        } else {
            //si no se mueve
            autos[k].accion = ESPERAR;
        }
    }
}

// ================== Main ==================
int main(void){
    // activa el utf-8, es para los emojis
    setlocale(LC_ALL, "");

    srand(42);

    Celda** mundo = crearMatriz(FILAS, COLUMNAS);
    generar_layout(mundo);
    poner_semaforos(mundo);

    Auto autos[N_AUTOS] = {
        {"Nissan","rojo",0,0,0,0,ESPERAR},
        {"Toyota","azul",0,0,0,0,ESPERAR},
        {"Kia","negro",0,0,0,0,ESPERAR},
        {"Mazda","blanco",0,0,0,0,ESPERAR},
        {"Ford","gris",0,0,0,0,ESPERAR},
        {"Audi","verde",0,0,0,0,ESPERAR},
    };
    colocar_autos_random(mundo, autos, N_AUTOS);

    // controlador del cruce
    CtrlCruce cruce;
    // luces iniciales
    cruce_init(&cruce, mundo);

    printf("Estado inicial:\n");
    imprimir(mundo);

    for(int t=0;t<MAX_TICKS;t++){
        // calcular luces del próximo tick
        Luz nextV, nextH;
        FaseInterseccion nextFase;
        int nextCont;
        cruce_compute_next(&cruce, &nextV, &nextH, &nextFase, &nextCont);

        // mover autos usando las luces actuales en el mapa
        mover_autos(mundo, autos, N_AUTOS);

        cruce_commit(&cruce, mundo, nextV, nextH, nextFase, nextCont);

        printf("Tick %d:\n", t+1);
        imprimir(mundo);
    }

    // liberar memoria
    for(int i=0;i<FILAS;i++){
        for(int j=0;j<COLUMNAS;j++){
            if(mundo[i][j].sem) free(mundo[i][j].sem);
        }
    }
    for(int i=0;i<FILAS;i++) free(mundo[i]);
    free(mundo);
    return 0;
}
