#include "ClassImagem.h"
#include "ClassException.h"
#include <wx/file.h>
#include <wx/log.h>
#include <wx/mstream.h>
#include <algorithm>
#include <string>
#include <vector>

using Bytes = std::vector<unsigned char>;

static const size_t MAXIMO_LIDO = 40 * 1024 * 1024;   // do arquivo escolhido
static const size_t MAXIMO_GRAVADO = 2 * 1024 * 1024; // acima disso, a imagem e comprimida de novo
static const int QUALIDADE = 90;                      // do JPG

static void Preparar(void)
{
    if (!wxImage::FindHandler(wxBITMAP_TYPE_JPEG)) {
        wxInitAllImageHandlers();
    }
}

static wxString Hexadecimal(const unsigned char* dados, size_t tamanho)
{
    static const char DIGITOS[] = "0123456789abcdef";
    std::string hex(tamanho * 2, '0');
    for (size_t i = 0; i < tamanho; i++) {
        hex[i * 2] = DIGITOS[dados[i] >> 4];
        hex[i * 2 + 1] = DIGITOS[dados[i] & 15];
    }
    return wxString::FromAscii(hex.data(), hex.size());
}

static wxImage Abrir(const Bytes& dados)
{
    Preparar();
    const wxLogNull sem_log; // a falha vira exception
    wxMemoryInputStream entrada(dados.data(), dados.size());
    wxImage imagem;
    if (dados.empty() || !imagem.LoadFile(entrada) || !imagem.IsOk()) {
        throw ERPException(L"O arquivo não é uma imagem que o ERP consiga abrir. Use JPG ou PNG.");
    }
    return imagem;
}

// O celular grava a foto deitada e diz, no EXIF do JPG, de que lado ela esta: de 1, que e o
// normal, a 8. Sem EXIF, ou com ele errado, vale 1.
static int Orientacao(const Bytes& dados)
{
    size_t bloco = 2; // depois do inicio do JPG
    while (bloco + 4 <= dados.size() && dados[bloco] == 0xFF && dados[bloco + 1] != 0xDA) {
        const size_t tamanho = (dados[bloco + 2] << 8) | dados[bloco + 3];
        const size_t exif = bloco + 4;
        if (dados[bloco + 1] == 0xE1 && exif + 14 <= dados.size() && std::equal(&dados[exif], &dados[exif] + 6, "Exif\0")) {
            const size_t tiff = exif + 6;
            const bool intel = dados[tiff] == 'I'; // os bytes menores vem primeiro
            const auto numero = [&](size_t posicao, int bytes) -> size_t {
                size_t valor = 0;
                for (int i = 0; i < bytes && posicao + bytes <= dados.size(); i++) {
                    valor |= static_cast<size_t>(dados[posicao + i]) << 8 * (intel ? i : bytes - 1 - i);
                }
                return valor;
            };
            const size_t lista = tiff + numero(tiff + 4, 4);
            const size_t total = numero(lista, 2);
            for (size_t i = 0; i < total && lista + 2 + (i + 1) * 12 <= dados.size(); i++) {
                const size_t item = lista + 2 + i * 12;
                if (numero(item, 2) == 0x0112) {
                    const size_t valor = numero(item + 8, 2);
                    return valor >= 1 && valor <= 8 ? static_cast<int>(valor) : 1;
                }
            }
            return 1;
        }
        bloco += 2 + std::max<size_t>(tamanho, 2);
    }
    return 1;
}

static wxImage Virar(const wxImage& imagem, int orientacao)
{
    switch (orientacao) {
    case 2: return imagem.Mirror();
    case 3: return imagem.Rotate180();
    case 4: return imagem.Mirror(false);
    case 5: return imagem.Rotate90().Mirror();
    case 6: return imagem.Rotate90();
    case 7: return imagem.Rotate90(false).Mirror();
    case 8: return imagem.Rotate90(false);
    }
    return imagem;
}

wxString ClassImagem::LerArquivo(const wxString& arquivo)
{
    Bytes dados;
    {
        const wxLogNull sem_log;
        wxFile entrada(arquivo);
        const wxFileOffset tamanho = entrada.IsOpened() ? entrada.Length() : wxInvalidOffset;
        if (tamanho > static_cast<wxFileOffset>(MAXIMO_LIDO)) {
            throw ERPException(wxString::Format(L"O arquivo \"%s\" é grande demais. O máximo é de %d MB.",
                arquivo, static_cast<int>(MAXIMO_LIDO / 1024 / 1024)));
        }
        dados.resize(tamanho > 0 ? static_cast<size_t>(tamanho) : 0);
        if (dados.empty() || entrada.Read(dados.data(), dados.size()) != static_cast<ssize_t>(dados.size())) {
            throw ERPException(wxString::Format(L"Não foi possível ler \"%s\", ou o arquivo está vazio.", arquivo));
        }
    }
    wxImage imagem = Abrir(dados);
    const bool jpg = dados.size() > 2 && dados[0] == 0xFF && dados[1] == 0xD8;
    const bool png = dados.size() > 4 && dados[0] == 0x89 && dados[1] == 'P' && dados[2] == 'N' && dados[3] == 'G';
    const int orientacao = jpg ? Orientacao(dados) : 1;
    const int lado = std::max(imagem.GetWidth(), imagem.GetHeight());
    if ((jpg || png) && orientacao == 1 && lado <= LADO_MAXIMO && dados.size() <= MAXIMO_GRAVADO) {
        return Hexadecimal(dados.data(), dados.size());
    }
    if (lado > LADO_MAXIMO) {
        imagem.Rescale(std::max(1, imagem.GetWidth() * LADO_MAXIMO / lado), std::max(1, imagem.GetHeight() * LADO_MAXIMO / lado),
            wxIMAGE_QUALITY_HIGH);
    }
    return ParaHex(Virar(imagem, orientacao));
}

wxImage ClassImagem::DoHex(const wxString& hex)
{
    const std::string texto = hex.utf8_string();
    const auto digito = [](char letra) {
        return letra >= '0' && letra <= '9' ? letra - '0' : letra >= 'a' && letra <= 'f' ? letra - 'a' + 10 :
            letra >= 'A' && letra <= 'F' ? letra - 'A' + 10 : 0;
    };
    Bytes dados(texto.size() / 2);
    for (size_t i = 0; i < dados.size(); i++) {
        dados[i] = static_cast<unsigned char>(digito(texto[i * 2]) << 4 | digito(texto[i * 2 + 1]));
    }
    return Abrir(dados);
}

wxString ClassImagem::ParaHex(wxImage imagem)
{
    Preparar();
    if (imagem.HasMask()) {
        imagem.InitAlpha();
    }
    if (imagem.HasAlpha()) { // o JPG nao tem transparencia: o fundo fica branco
        unsigned char* cor = imagem.GetData();
        const unsigned char* alfa = imagem.GetAlpha();
        for (size_t i = 0; i < static_cast<size_t>(imagem.GetWidth()) * imagem.GetHeight(); i++) {
            for (size_t j = i * 3; j < i * 3 + 3; j++) {
                cor[j] = static_cast<unsigned char>((cor[j] * alfa[i] + 255 * (255 - alfa[i])) / 255);
            }
        }
        imagem.ClearAlpha();
    }
    imagem.SetOption(wxIMAGE_OPTION_QUALITY, QUALIDADE);
    const wxLogNull sem_log;
    wxMemoryOutputStream saida;
    if (!imagem.SaveFile(saida, wxBITMAP_TYPE_JPEG)) {
        throw ERPException(L"Não foi possível converter a imagem para JPG.");
    }
    Bytes dados(saida.GetSize());
    saida.CopyTo(dados.data(), dados.size());
    return Hexadecimal(dados.data(), dados.size());
}
