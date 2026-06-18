#pragma once
#define _CRT_SECURE_NO_WARNINGS 1
#define _WINSOCK_DEPRECATED_NO_WARNINGS 1
#pragma comment(lib,"pthreadVC2.lib")
#define HAVE_STRUCT_TIMESPEC

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>

#define SEMENTE       42     /* Semente fixa para reproducibilidade */

#define LINHAS       15000   /* Altura da matriz principal        */
#define COLUNAS      15000   /* Largura da matriz principal       */

#define BLOCO_LINHAS  100    /* Altura de cada macrobloco   único que muda      */
#define BLOCO_COLUNAS 100    /* Largura de cada macrobloco    único que muda    */

#define NUM_THREADS   2      /* Numero de threads para busca paralela
                               (ajuste conforme nucleos fisicos da sua CPU) */

                            
int** matriz;               
long long total_primos;     
int proximo_bloco;          
int total_blocos;           

pthread_mutex_t mutex_primos; 
pthread_mutex_t mutex_bloco;  

 
int ehPrimo(int n) {
    if (n < 2) return 0;
    if (n == 2) return 1;
    if (n % 2 == 0) return 0;

    int raiz = (int)sqrt((double)n); 

    for (int i = 3; i <= raiz; i += 2) {
        if (n % i == 0) return 0;
    }
    return 1;
}


int alocarMatriz(void) {
    matriz = (int**)malloc(LINHAS * sizeof(int*));
    if (matriz == NULL) {
        fprintf(stderr, "ERRO: falha ao alocar vetor de ponteiros da matriz.\n");
        return 0;
    }

    for (int i = 0; i < LINHAS; i++) {
        matriz[i] = (int*)malloc(COLUNAS * sizeof(int));
        if (matriz[i] == NULL) {
            fprintf(stderr, "ERRO: falha ao alocar linha %d da matriz.\n", i);
           
            for (int j = 0; j < i; j++) free(matriz[j]);
            free(matriz);
            return 0;
        }
    }
    return 1;
}


void liberarMatriz(void) {
    for (int i = 0; i < LINHAS; i++) {
        free(matriz[i]);
    }
    free(matriz);
}


void gerarMatriz(void) {
    srand(SEMENTE);
    for (int i = 0; i < LINHAS; i++) {
        for (int j = 0; j < COLUNAS; j++) {
            matriz[i][j] = rand() % 32000;
        }
    }
}


void calcularCoordenadasBloco(int indice_bloco,
    int* lin_ini, int* col_ini,
    int* lin_fim, int* col_fim) {
   
    int blocos_por_linha = COLUNAS / BLOCO_COLUNAS;

    int bloco_linha = indice_bloco / blocos_por_linha;
    int bloco_col = indice_bloco % blocos_por_linha;

    *lin_ini = bloco_linha * BLOCO_LINHAS;
    *col_ini = bloco_col * BLOCO_COLUNAS;
    *lin_fim = *lin_ini + BLOCO_LINHAS;
    *col_fim = *col_ini + BLOCO_COLUNAS;
}



long long BuscaSerial(void) {
    long long primos = 0;
    for (int i = 0; i < LINHAS; i++) {
        for (int j = 0; j < COLUNAS; j++) {
            if (ehPrimo(matriz[i][j])) primos++;
        }
    }
    return primos;
}



void* runner(void* param) {
    while (1) {
        
        pthread_mutex_lock(&mutex_bloco);

        if (proximo_bloco >= total_blocos) {
            
            pthread_mutex_unlock(&mutex_bloco);
            break;
        }

        int meu_bloco = proximo_bloco;
        proximo_bloco++;

        pthread_mutex_unlock(&mutex_bloco);
        
        int lin_ini, col_ini, lin_fim, col_fim;
        calcularCoordenadasBloco(meu_bloco, &lin_ini, &col_ini, &lin_fim, &col_fim);

        long long primos_locais = 0;

        for (int i = lin_ini; i < lin_fim; i++) {
            for (int j = col_ini; j < col_fim; j++) {
                if (ehPrimo(matriz[i][j])) primos_locais++;
            }
        }

   
        pthread_mutex_lock(&mutex_primos);
        total_primos += primos_locais;
        pthread_mutex_unlock(&mutex_primos);
      
    }

    pthread_exit(0);
}



long long BuscaParalela(void) {
    
    int blocos_por_linha = COLUNAS / BLOCO_COLUNAS;
    int blocos_por_col = LINHAS / BLOCO_LINHAS;
    total_blocos = blocos_por_linha * blocos_por_col;
    proximo_bloco = 0;
    total_primos = 0;

    /* Inicializa mutexes */
    pthread_mutex_init(&mutex_primos, NULL);
    pthread_mutex_init(&mutex_bloco, NULL);

  
    pthread_t threads[NUM_THREADS];
    pthread_attr_t attr;
    pthread_attr_init(&attr);

    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_create(&threads[i], &attr, runner, NULL);
    }

    
    for (int i = 0; i < NUM_THREADS; i++) {
        pthread_join(threads[i], NULL);
    }

    pthread_mutex_destroy(&mutex_primos);
    pthread_mutex_destroy(&mutex_bloco);

    return total_primos;
}


int main(void) {
    printf("=======================================================\n");
    printf("  Contagem de Primos com PThreads\n");
    printf("  Matriz: %d x %d  |  Bloco: %d x %d  |  Threads: %d\n",
        LINHAS, COLUNAS, BLOCO_LINHAS, BLOCO_COLUNAS, NUM_THREADS);
    printf("=======================================================\n\n");

    if (LINHAS % BLOCO_LINHAS != 0 || COLUNAS % BLOCO_COLUNAS != 0) {
        fprintf(stderr,
            "ERRO: A matriz (%dx%d) nao e divisivel pelos macroblocos (%dx%d).\n"
            "      Ajuste os #defines para que LINHAS%%BLOCO_LINHAS == 0\n"
            "      e COLUNAS%%BLOCO_COLUNAS == 0.\n",
            LINHAS, COLUNAS, BLOCO_LINHAS, BLOCO_COLUNAS);
        return 1;
    }

    printf("[1] Alocando matriz %d x %d...\n", LINHAS, COLUNAS);
    if (!alocarMatriz()) return 1;
    printf("    OK.\n\n");

  
    printf("[2] Gerando numeros aleatorios (semente = %d)...\n", SEMENTE);
    gerarMatriz();
    printf("    OK.\n\n");

    
    printf("[3] Executando Busca Serial...\n");

    clock_t t_inicio, t_fim;

    t_inicio = clock();

    long long primos_serial = BuscaSerial();

    t_fim = clock();

    double tempo_serial =
        (double)(t_fim - t_inicio) / CLOCKS_PER_SEC;

    printf("    Primos encontrados (serial):   %lld\n", primos_serial);
    printf("    Tempo serial:                  %.4f segundos\n\n", tempo_serial);

    
    printf("[4] Executando Busca Paralela (%d threads)...\n", NUM_THREADS);

    t_inicio = clock();

    long long primos_paralelo = BuscaParalela();

    t_fim = clock();

    double tempo_paralelo =
        (double)(t_fim - t_inicio) / CLOCKS_PER_SEC;

    printf("    Primos encontrados (paralelo): %lld\n", primos_paralelo);
    printf("    Tempo paralelo:                %.4f segundos\n\n", tempo_paralelo);

    
    printf("=======================================================\n");
    if (primos_serial == primos_paralelo) {
        printf("  VERIFICACAO: OK, ambos encontraram %lld primos.\n", primos_serial);
    }
    else {
        printf("  VERIFICACAO: ERRO: serial=%lld  paralelo=%lld\n",
            primos_serial, primos_paralelo);
    }

    double speedup = tempo_serial / tempo_paralelo;
    printf("  Speedup (Lei de Amdahl):       %.4fx\n", speedup);
    printf("=======================================================\n");

    printf("Fim do programa\n");
    system("pause");

    liberarMatriz();

    return 0;
}