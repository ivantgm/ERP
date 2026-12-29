#include "ClassQRCode.h"
#include "ClassException.h"
#include <algorithm>
#include <cstdlib>
#include <utility>

// Do nivel M, para cada versao: os bytes de correcao de cada bloco, e em quantos blocos o texto e dividido.
static const int CORRECAO[] = { 0, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26, 30, 22, 22, 24, 24, 28, 28, 26, 26, 26, 26, 28, 28, 28, 28, 28, 28, 28, 28,
    28, 28, 28, 28, 28, 28, 28, 28, 28, 28, 28 };
static const int BLOCOS[] = { 0, 1, 1, 1, 2, 2, 4, 4, 4, 5, 5, 5, 8, 9, 9, 10, 10, 11, 13, 14, 16, 17, 17, 18, 20, 21, 23, 25, 26, 28, 29, 31, 33, 35,
    37, 38, 40, 43, 45, 47, 49 };
static const int MAIOR = 40;

using Bytes = std::vector<unsigned char>;

// Onde ficam os quadrados de alinhamento, nas linhas e nas colunas.
static std::vector<int> Alinhamentos(int versao)
{
    if (versao == 1) {
        return {};
    }
    const int quantos = versao / 7 + 2, passo = versao == 32 ? 26 : (versao * 4 + quantos * 2 + 1) / (quantos * 2 - 2) * 2;
    std::vector<int> posicoes(quantos, 6);
    for (int i = quantos - 1, posicao = versao * 4 + 10; i > 0; i--, posicao -= passo) {
        posicoes[i] = posicao;
    }
    return posicoes;
}

static int BytesNoTotal(int versao) // do texto e da correcao
{
    int pontos = (16 * versao + 128) * versao + 64;
    if (versao >= 2) {
        const int quantos = versao / 7 + 2;
        pontos -= (25 * quantos - 10) * quantos - 55;
        pontos -= versao >= 7 ? 36 : 0;
    }
    return pontos / 8;
}

static int BytesDoTexto(int versao)
{
    return BytesNoTotal(versao) - CORRECAO[versao] * BLOCOS[versao];
}

// ---- Correcao de erros (Reed-Solomon, no corpo GF(256) com o polinomio 0x11D)

static unsigned char Multiplicar(unsigned char a, unsigned char b)
{
    int produto = 0;
    for (int i = 7; i >= 0; i--) {
        produto = (produto << 1) ^ ((produto >> 7) * 0x11D);
        produto ^= ((b >> i) & 1) * a;
    }
    return static_cast<unsigned char>(produto);
}

static Bytes Divisor(int grau)
{
    Bytes divisor(grau, 0);
    divisor.back() = 1;
    unsigned char raiz = 1;
    for (int i = 0; i < grau; i++) {
        for (int j = 0; j < grau; j++) {
            divisor[j] = static_cast<unsigned char>(Multiplicar(divisor[j], raiz) ^ (j + 1 < grau ? divisor[j + 1] : 0));
        }
        raiz = Multiplicar(raiz, 2);
    }
    return divisor;
}

static Bytes Correcao(const Bytes& bloco, const Bytes& divisor)
{
    Bytes resto(divisor.size(), 0);
    for (const unsigned char byte : bloco) {
        const unsigned char fator = byte ^ resto[0];
        resto.erase(resto.begin());
        resto.push_back(0);
        for (size_t i = 0; i < resto.size(); i++) {
            resto[i] ^= Multiplicar(divisor[i], fator);
        }
    }
    return resto;
}

// Cada bloco com a sua correcao, e os bytes deles intercalados. Os primeiros podem ter um byte a menos que os outros.
static Bytes Intercalar(const Bytes& texto, int versao)
{
    const int blocos = BLOCOS[versao], correcao = CORRECAO[versao], total = BytesNoTotal(versao);
    const int curtos = blocos - total % blocos, curto = total / blocos - correcao;
    const Bytes divisor = Divisor(correcao);
    std::vector<Bytes> dados, correcoes;
    size_t inicio = 0;
    for (int i = 0; i < blocos; i++) {
        const size_t tamanho = curto + (i < curtos ? 0 : 1);
        dados.emplace_back(texto.begin() + inicio, texto.begin() + inicio + tamanho);
        correcoes.push_back(Correcao(dados.back(), divisor));
        inicio += tamanho;
    }
    Bytes juntos;
    for (int i = 0; i <= curto; i++) {
        for (const Bytes& bloco : dados) {
            if (i < static_cast<int>(bloco.size())) {
                juntos.push_back(bloco[i]);
            }
        }
    }
    for (int i = 0; i < correcao; i++) {
        for (const Bytes& bloco : correcoes) {
            juntos.push_back(bloco[i]);
        }
    }
    return juntos;
}

// ---- Montagem

ClassQRCode::ClassQRCode(const std::string& texto)
{
    const auto cabecalho = [](int versao) { return versao < 10 ? 12 : 20; }; // em bits: o tipo e o tamanho do texto
    versao = 1;
    while (static_cast<int>(texto.size()) > (BytesDoTexto(versao) * 8 - cabecalho(versao)) / 8) {
        if (++versao > MAIOR) {
            throw ERPException(L"O texto é grande demais para um QR Code.");
        }
    }
    lado = versao * 4 + 17;
    pontos.assign(lado, std::vector<bool>(lado, false));
    fixos = pontos;

    std::vector<bool> bits;
    const auto por = [&bits](unsigned valor, int quantos) {
        for (int i = quantos - 1; i >= 0; i--) {
            bits.push_back((valor >> i) & 1);
        }
    };
    por(4, 4); // um byte por caractere
    por(static_cast<unsigned>(texto.size()), cabecalho(versao) - 4);
    for (const char letra : texto) {
        por(static_cast<unsigned char>(letra), 8);
    }
    const size_t cabem = static_cast<size_t>(BytesDoTexto(versao)) * 8;
    por(0, static_cast<int>(std::min<size_t>(4, cabem - bits.size())));
    por(0, static_cast<int>((8 - bits.size() % 8) % 8));
    for (unsigned sobra = 0xEC; bits.size() < cabem; sobra ^= 0xEC ^ 0x11) {
        por(sobra, 8);
    }
    Bytes bytes(bits.size() / 8, 0);
    for (size_t i = 0; i < bits.size(); i++) {
        bytes[i / 8] |= static_cast<unsigned char>(bits[i] << (7 - i % 8));
    }

    PorFixos();
    PorDados(Intercalar(bytes, versao));
    int melhor = 0, menor = -1; // a mascara que deixa o desenho mais facil de ler
    for (int mascara = 0; mascara < 8; mascara++) {
        Mascarar(mascara);
        PorFormato(mascara);
        const int penalidade = Penalidade();
        if (menor < 0 || penalidade < menor) {
            melhor = mascara;
            menor = penalidade;
        }
        Mascarar(mascara);
    }
    Mascarar(melhor);
    PorFormato(melhor);
}

void ClassQRCode::Fixo(int linha, int coluna, bool preto)
{
    pontos[linha][coluna] = preto;
    fixos[linha][coluna] = true;
}

void ClassQRCode::PorFixos(void)
{
    for (int i = 0; i < lado; i++) {
        Fixo(6, i, i % 2 == 0);
        Fixo(i, 6, i % 2 == 0);
    }
    const int ultimo = lado - 1;
    for (const auto& canto : { std::make_pair(3, 3), std::make_pair(3, ultimo - 3), std::make_pair(ultimo - 3, 3) }) {
        for (int i = -4; i <= 4; i++) { // com a borda branca
            for (int j = -4; j <= 4; j++) {
                const int linha = canto.first + i, coluna = canto.second + j, distancia = std::max(std::abs(i), std::abs(j));
                if (linha >= 0 && linha < lado && coluna >= 0 && coluna < lado) {
                    Fixo(linha, coluna, distancia != 2 && distancia != 4);
                }
            }
        }
    }
    const std::vector<int> posicoes = Alinhamentos(versao);
    for (const int linha : posicoes) {
        for (const int coluna : posicoes) {
            if ((linha == 6 && coluna == 6) || (linha == 6 && coluna == posicoes.back()) || (linha == posicoes.back() && coluna == 6)) {
                continue; // ali estao os cantos
            }
            for (int i = -2; i <= 2; i++) {
                for (int j = -2; j <= 2; j++) {
                    Fixo(linha + i, coluna + j, std::max(std::abs(i), std::abs(j)) != 1);
                }
            }
        }
    }
    PorFormato(0); // so para reservar o lugar
    if (versao >= 7) {
        int resto = versao;
        for (int i = 0; i < 12; i++) {
            resto = (resto << 1) ^ ((resto >> 11) * 0x1F25);
        }
        const int bits = versao << 12 | resto;
        for (int i = 0; i < 18; i++) {
            const bool preto = (bits >> i) & 1;
            Fixo(i / 3, lado - 11 + i % 3, preto);
            Fixo(lado - 11 + i % 3, i / 3, preto);
        }
    }
}

void ClassQRCode::PorFormato(int mascara)
{
    int resto = mascara; // o nivel M e o 00
    for (int i = 0; i < 10; i++) {
        resto = (resto << 1) ^ ((resto >> 9) * 0x537);
    }
    const int bits = (mascara << 10 | resto) ^ 0x5412;
    const auto bit = [bits](int i) { return ((bits >> i) & 1) != 0; };
    for (int i = 0; i <= 5; i++) {
        Fixo(i, 8, bit(i));
    }
    Fixo(7, 8, bit(6));
    Fixo(8, 8, bit(7));
    Fixo(8, 7, bit(8));
    for (int i = 9; i < 15; i++) {
        Fixo(8, 14 - i, bit(i));
    }
    for (int i = 0; i < 8; i++) {
        Fixo(8, lado - 1 - i, bit(i));
    }
    for (int i = 8; i < 15; i++) {
        Fixo(lado - 15 + i, 8, bit(i));
    }
    Fixo(lado - 8, 8, true);
}

// De baixo para cima e de cima para baixo, em faixas de duas colunas, a partir da direita.
void ClassQRCode::PorDados(const Bytes& bytes)
{
    size_t i = 0;
    for (int direita = lado - 1; direita >= 1; direita -= 2) {
        if (direita == 6) {
            direita = 5;
        }
        const bool subindo = ((direita + 1) & 2) == 0;
        for (int passo = 0; passo < lado; passo++) {
            const int linha = subindo ? lado - 1 - passo : passo;
            for (const int coluna : { direita, direita - 1 }) {
                if (!fixos[linha][coluna] && i < bytes.size() * 8) {
                    pontos[linha][coluna] = (bytes[i / 8] >> (7 - i % 8)) & 1;
                    i++;
                }
            }
        }
    }
}

void ClassQRCode::Mascarar(int mascara)
{
    for (int i = 0; i < lado; i++) {
        for (int j = 0; j < lado; j++) {
            bool inverte = false;
            switch (mascara) {
            case 0: inverte = (i + j) % 2 == 0; break;
            case 1: inverte = i % 2 == 0; break;
            case 2: inverte = j % 3 == 0; break;
            case 3: inverte = (i + j) % 3 == 0; break;
            case 4: inverte = (i / 2 + j / 3) % 2 == 0; break;
            case 5: inverte = i * j % 2 + i * j % 3 == 0; break;
            case 6: inverte = (i * j % 2 + i * j % 3) % 2 == 0; break;
            case 7: inverte = ((i + j) % 2 + i * j % 3) % 2 == 0; break;
            }
            if (inverte && !fixos[i][j]) {
                pontos[i][j] = !pontos[i][j];
            }
        }
    }
}

// Pelas quatro regras da norma: sequencias da mesma cor, blocos de 2x2, o que parece um canto e a falta de equilibrio.
int ClassQRCode::Penalidade(void) const
{
    int soma = 0, pretos = 0;
    for (const bool deitado : { true, false }) {
        const auto ponto = [&](int i, int j) { return deitado ? Preto(i, j) : Preto(j, i); };
        for (int i = 0; i < lado; i++) {
            int seguidos = 0;
            unsigned ultimos = 0;
            for (int j = 0; j < lado; j++) {
                seguidos = j > 0 && ponto(i, j) == ponto(i, j - 1) ? seguidos + 1 : 1;
                soma += seguidos == 5 ? 3 : seguidos > 5 ? 1 : 0;
                ultimos = (ultimos << 1 | (ponto(i, j) ? 1 : 0)) & 0x7FF;
                soma += j >= 10 && (ultimos == 0x5D0 || ultimos == 0x05D) ? 40 : 0; // 1011101, com 4 brancos de um lado
            }
        }
    }
    for (int i = 0; i < lado; i++) {
        for (int j = 0; j < lado; j++) {
            pretos += Preto(i, j) ? 1 : 0;
            if (i > 0 && j > 0 && Preto(i, j) == Preto(i - 1, j) && Preto(i, j) == Preto(i, j - 1) && Preto(i, j) == Preto(i - 1, j - 1)) {
                soma += 3;
            }
        }
    }
    return soma + std::abs(pretos * 20 - lado * lado * 10) / (lado * lado) * 10;
}
