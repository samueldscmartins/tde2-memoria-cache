#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#define POPEN _popen
#define PCLOSE _pclose
#define DEFAULT_BIN "simula_cache.exe"
#define SLEEP_MS(ms) Sleep(ms)
#else
#include <unistd.h>
#define POPEN popen
#define PCLOSE pclose
#define DEFAULT_BIN "./simula_cache"
#define SLEEP_MS(ms) usleep((useconds_t)(ms) * 1000u)
#endif

#define HIT_TIME_NS 4
#define MEM_TIME_NS 60

typedef struct {
    unsigned int linhas;
    unsigned int tam_linha;
    unsigned int assoc;
    int escrita;
    char hit_txt[32];
    char amat_txt[32];
    double hit_exato;
    unsigned long long leituras_mp;
    unsigned long long escritas_mp;
} SimRes;

static void trocar_ponto_virgula(char *dst, size_t sz, double val, int casas) {
    char fmt[16];
    size_t i;

    snprintf(fmt, sizeof(fmt), "%%.%df", casas);
    snprintf(dst, sz, fmt, val);

    for (i = 0; dst[i] != '\0'; i++) {
        if (dst[i] == '.') {
            dst[i] = ',';
        }
    }
}

static unsigned long long contar_acessos(const char *path) {
    FILE *fp = fopen(path, "r");
    char addr[64];
    char op;
    unsigned long long total = 0;

    if (!fp) {
        return 0;
    }

    while (fscanf(fp, "%63s %c", addr, &op) == 2) {
        if (op == 'R' || op == 'W') {
            total++;
        }
    }

    fclose(fp);
    return total;
}

static int executar_sim(
    const char *bin,
    const char *trace,
    unsigned long long total_acessos,
    int escrita,
    unsigned int tam_linha,
    unsigned int linhas,
    unsigned int assoc,
    const char *subst,
    SimRes *out
) {
    char cmd[512];
    char line[256];
    FILE *pipe;
    int found = 0;

    snprintf(
        cmd,
        sizeof(cmd),
        "%s \"%s\" %d %u %u %u %d %s %d",
        bin,
        trace,
        escrita,
        tam_linha,
        linhas,
        assoc,
        HIT_TIME_NS,
        subst,
        MEM_TIME_NS
    );

    pipe = POPEN(cmd, "r");
    if (!pipe) {
        return 0;
    }

    memset(out, 0, sizeof(*out));
    out->escrita = escrita;
    out->tam_linha = tam_linha;
    out->linhas = linhas;
    out->assoc = assoc;

    while (fgets(line, sizeof(line), pipe) != NULL) {
        unsigned int p_linhas;
        char p_hit[32];
        char p_amat[32];
        unsigned long long p_r;
        unsigned long long p_w;

        if (sscanf(line, "| %u | %31s | %31s | %llu | %llu |", &p_linhas, p_hit, p_amat, &p_r, &p_w) == 5) {
            size_t len = strlen(p_hit);
            if (len > 0 && p_hit[len - 1] == '%') {
                p_hit[len - 1] = '\0';
            }
            snprintf(out->hit_txt, sizeof(out->hit_txt), "%s", p_hit);
            snprintf(out->amat_txt, sizeof(out->amat_txt), "%s", p_amat);
            out->leituras_mp = p_r;
            out->escritas_mp = p_w;
            if (total_acessos > p_r) {
                out->hit_exato = ((double)(total_acessos - p_r) / (double)total_acessos) * 100.0;
            }
            found = 1;
        }
    }

    if (PCLOSE(pipe) != 0 || !found) {
        return 0;
    }

    return 1;
}

static int run_exp1(const char *bin, const char *trace, unsigned long long total) {
    static const unsigned int lista[] = {8, 16, 32, 64, 128, 256, 512, 1024};
    size_t count = sizeof(lista) / sizeof(lista[0]);
    size_t i;

    printf("\n=== Experimento 1: Impacto do Tamanho da Cache (128 B, WT, LRU, 4 vias) ===\n");
    printf("%-8s %-10s %-10s %-11s %-10s %-10s %-10s\n",
           "Blocos", "Bytes", "Hit(%)", "Exato(%)", "AMAT(ns)", "Leit_MP", "Escr_MP");

    for (i = 0; i < count; i++) {
        SimRes res;
        char exato_pt[32];

        if (!executar_sim(bin, trace, total, 0, 128, lista[i], 4, "LRU", &res)) {
            return 0;
        }

        trocar_ponto_virgula(exato_pt, sizeof(exato_pt), res.hit_exato, 4);
        printf("%-8u %-10u %-10s %-11s %-10s %-10llu %-10llu\n",
               res.linhas, res.linhas * 128u, res.hit_txt, exato_pt, res.amat_txt,
               res.leituras_mp, res.escritas_mp);
    }

    return 1;
}

static int run_exp2(const char *bin, const char *trace, unsigned long long total) {
    static const unsigned int blocos[] = {8, 16, 32, 64, 128, 256, 512, 1024, 2048, 4096};
    size_t count = sizeof(blocos) / sizeof(blocos[0]);
    size_t i;

    printf("\n=== Experimento 2: Impacto do Tamanho do Bloco (8 KB, WT, LRU, 2 vias) ===\n");
    printf("%-8s %-8s %-10s %-11s %-10s %-10s %-10s\n",
           "Bloco", "Linhas", "Hit(%)", "Exato(%)", "AMAT(ns)", "Leit_MP", "Escr_MP");

    for (i = 0; i < count; i++) {
        SimRes res;
        char exato_pt[32];
        unsigned int linhas = 8192u / blocos[i];

        if (!executar_sim(bin, trace, total, 0, blocos[i], linhas, 2, "LRU", &res)) {
            return 0;
        }

        trocar_ponto_virgula(exato_pt, sizeof(exato_pt), res.hit_exato, 4);
        printf("%-8u %-8u %-10s %-11s %-10s %-10llu %-10llu\n",
               res.tam_linha, res.linhas, res.hit_txt, exato_pt, res.amat_txt,
               res.leituras_mp, res.escritas_mp);
    }

    return 1;
}

static int run_exp3(const char *bin, const char *trace, unsigned long long total) {
    static const unsigned int assocs[] = {1, 2, 4, 8, 16, 32, 64};
    size_t count = sizeof(assocs) / sizeof(assocs[0]);
    size_t i;

    printf("\n=== Experimento 3: Impacto da Associatividade (8 KB, 128 B, WB, LRU) ===\n");
    printf("%-8s %-10s %-11s %-10s %-10s %-10s\n",
           "Assoc", "Hit(%)", "Exato(%)", "AMAT(ns)", "Leit_MP", "Escr_MP");

    for (i = 0; i < count; i++) {
        SimRes res;
        char exato_pt[32];

        if (!executar_sim(bin, trace, total, 1, 128, 64, assocs[i], "LRU", &res)) {
            return 0;
        }

        trocar_ponto_virgula(exato_pt, sizeof(exato_pt), res.hit_exato, 4);
        printf("%-8u %-10s %-11s %-10s %-10llu %-10llu\n",
               res.assoc, res.hit_txt, exato_pt, res.amat_txt,
               res.leituras_mp, res.escritas_mp);
    }

    return 1;
}

static int run_exp4(const char *bin, const char *trace, unsigned long long total) {
    static const unsigned int lista[] = {16, 32, 64, 128, 256, 512, 1024};
    size_t count = sizeof(lista) / sizeof(lista[0]);
    size_t i;

    printf("\n=== Experimento 4: Politica de Substituicao LRU vs Aleatoria (128 B, WT, 4 vias) ===\n");
    printf("%-8s %-10s %-10s %-10s %-10s %-10s %-10s\n",
           "Blocos", "Bytes", "LRU(%)", "LRU_R", "Rand(%)", "Rand_R", "Rand_AMAT");

    for (i = 0; i < count; i++) {
        SimRes lru;
        SimRes rnd;

        if (!executar_sim(bin, trace, total, 0, 128, lista[i], 4, "LRU", &lru)) {
            return 0;
        }

        SLEEP_MS(1100);

        if (!executar_sim(bin, trace, total, 0, 128, lista[i], 4, "Aleatoria", &rnd)) {
            return 0;
        }

        printf("%-8u %-10u %-10s %-10llu %-10s %-10llu %-10s\n",
               lista[i], lista[i] * 128u, lru.hit_txt, lru.leituras_mp,
               rnd.hit_txt, rnd.leituras_mp, rnd.amat_txt);
    }

    return 1;
}

static int run_exp5(const char *bin, const char *trace, unsigned long long total) {
    static const unsigned int caches_kb[] = {8, 16};
    static const unsigned int blocos[] = {64, 128};
    static const unsigned int assocs[] = {2, 4};
    int pol;

    for (pol = 0; pol <= 1; pol++) {
        const char *nome = pol == 0 ? "write-through" : "write-back";
        unsigned long long soma_r = 0;
        unsigned long long soma_w = 0;
        unsigned long long soma_t = 0;
        unsigned int n = 0;
        size_t ic;
        size_t ib;
        size_t ia;
        char mr[32];
        char mw[32];
        char mt[32];

        printf("\n=== Experimento 5 (%s): Largura de Banda (LRU) ===\n", nome);
        printf("%-8s %-8s %-8s %-10s %-10s %-10s\n",
               "Cache", "Bloco", "Assoc", "Leit_MP", "Escr_MP", "Total_MP");

        for (ic = 0; ic < 2; ic++) {
            for (ib = 0; ib < 2; ib++) {
                for (ia = 0; ia < 2; ia++) {
                    SimRes res;
                    unsigned int linhas = (caches_kb[ic] * 1024u) / blocos[ib];
                    unsigned long long tot;

                    if (!executar_sim(bin, trace, total, pol, blocos[ib], linhas, assocs[ia], "LRU", &res)) {
                        return 0;
                    }

                    tot = res.leituras_mp + res.escritas_mp;
                    soma_r += res.leituras_mp;
                    soma_w += res.escritas_mp;
                    soma_t += tot;
                    n++;

                    printf("%-8u %-8u %-8u %-10llu %-10llu %-10llu\n",
                           caches_kb[ic], blocos[ib], assocs[ia],
                           res.leituras_mp, res.escritas_mp, tot);
                }
            }
        }

        trocar_ponto_virgula(mr, sizeof(mr), (double)soma_r / n, 4);
        trocar_ponto_virgula(mw, sizeof(mw), (double)soma_w / n, 4);
        trocar_ponto_virgula(mt, sizeof(mt), (double)soma_t / n, 4);
        printf("Media (%s): Leituras=%s | Escritas=%s | Total=%s\n", nome, mr, mw, mt);
    }

    return 1;
}

int main(int argc, char **argv) {
    const char *trace;
    const char *bin;
    unsigned long long total_acessos;

    if (argc < 2 || argc > 3) {
        printf("Uso: %s arquivo_trace [binario_simula_cache]\n", argv[0]);
        return 1;
    }

    trace = argv[1];
    bin = argc == 3 ? argv[2] : DEFAULT_BIN;
    total_acessos = contar_acessos(trace);

    if (total_acessos == 0) {
        printf("Falha ao ler acessos de %s.\n", trace);
        return 1;
    }

    printf("Arquivo: %s (%llu acessos) | Simulador: %s\n", trace, total_acessos, bin);

    if (!run_exp1(bin, trace, total_acessos)) {
        return 1;
    }
    if (!run_exp2(bin, trace, total_acessos)) {
        return 1;
    }
    if (!run_exp3(bin, trace, total_acessos)) {
        return 1;
    }
    if (!run_exp4(bin, trace, total_acessos)) {
        return 1;
    }
    if (!run_exp5(bin, trace, total_acessos)) {
        return 1;
    }

    return 0;
}
