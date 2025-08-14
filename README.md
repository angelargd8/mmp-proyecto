# mini mini proyecto openmp paralela

## como correr el miniproyecto:

### Windows
primero instalr minWG
```
gcc --version
```
Compilar main: (la W es para diferenciar entre linux y windows)
```
gcc main.c -o mainW
```
### Linux
Primero debe tener instalado openmp, verificar con el siguiente comando:
```
gcc -fopenmp --version
```

Compilar simulacion_paralela.c con paralelismo:
```
gcc -std=c11 -fopenmp simulacion_paralela.c -o main
```
Luego:
```
./main
```

Compilar simulacion_paralela.c sin paralelismo:
```
gcc simulacion_secuencial.c -O2 -o sec
```
Luego:
```
./sec
```
O dos formas más fáciles:

```
gcc -std=c11 -fopenmp simulacion_paralela.c -o main && ./main

```

```
gcc simulacion_secuencial.c -O2 -o sec && ./sec
```
