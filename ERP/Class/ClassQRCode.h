#pragma once

#include <string>
#include <vector>

// Um QR Code (ISO/IEC 18004) com um texto, no menor tamanho em que ele cabe, e com a correcao de erros do nivel M, de
// 15%, que a NFC-e pede. Os textos daqui misturam letras, numeros e sinais, e por isso cada caractere ocupa um byte.
class ClassQRCode
{
public:
    // "texto" em UTF-8, com ate 2331 bytes. Lanca ERPException se for maior.
    explicit ClassQRCode(const std::string& texto);

    int Lado(void) const { return lado; } // em quadradinhos, sem a margem branca, que precisa ter 4 em volta
    bool Preto(int linha, int coluna) const { return pontos[linha][coluna]; }

private:
    int versao; // de 1 a 40, que da o tamanho
    int lado;
    std::vector<std::vector<bool>> pontos;
    std::vector<std::vector<bool>> fixos; // os que nao sao do texto, e a mascara nao muda

    void Fixo(int linha, int coluna, bool preto);
    void PorFixos(void);
    void PorFormato(int mascara);
    void PorDados(const std::vector<unsigned char>& bytes);
    void Mascarar(int mascara); // duas vezes, volta ao que era
    int Penalidade(void) const;
};
