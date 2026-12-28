#pragma once

#include <wx/dc.h>
#include <wx/image.h>
#include <wx/string.h>
#include <memory>
#include <string>
#include <vector>

class wxPdfDocument;

// Um documento para imprimir, como o DANFE: paginas com linhas, textos e imagens, nas medidas do papel, em milimetros,
// a partir do canto de cima. Quem monta desenha uma vez, e o mesmo desenho vai para a tela e a impressora, com Desenhar(),
// e para o PDF, com PDF().
//
// As linhas de um texto quebram no mesmo lugar nos tres, porque a largura dele e sempre a da Times do PDF, que e igual
// a da Times New Roman.
class ClassDesenho
{
public:
    static constexpr double MARGEM = 5; // em branco, em volta: quase nenhuma impressora chega na borda do papel

    enum class Lado { Esquerda, Centro, Direita };
    struct Fonte
    {
        double pontos;
        bool negrito = false;
        double Altura(void) const { return pontos * 25.4 / 72 * 1.15; } // de uma linha, em mm
    };

    ClassDesenho(const wxString& titulo, double largura = 210, double altura = 297); // A4
    ~ClassDesenho(void);
    ClassDesenho(const ClassDesenho&) = delete;
    ClassDesenho& operator=(const ClassDesenho&) = delete;

    const wxString& Titulo(void) const { return titulo; }
    double Largura(void) const { return largura; }
    double Altura(void) const { return altura; }
    int Paginas(void) const { return static_cast<int>(paginas.size()); }

    // ---- Montar. Tudo vai para a pagina atual, que e a ultima, ate alguem escolher outra.

    void NovaPagina(void);
    void IrPara(int pagina) { atual = pagina; } // a primeira e 0

    void Linha(double x1, double y1, double x2, double y2, bool tracejada = false);
    void Quadro(double x, double y, double l, double a, bool cinza = false); // so o contorno, ou com o fundo cinza
    // Uma linha de texto, com o alto dela em "y". O que nao couber na largura diminui e, so em ultimo caso, e cortado.
    void Texto(double x, double y, double l, const wxString& texto, const Fonte& fonte, Lado lado = Lado::Esquerda);
    // Grande e cinza, atras de tudo o que esta na pagina.
    void Fundo(double y, const wxString& texto, double pontos);
    // No meio do espaco, sem deformar.
    void Imagem(double x, double y, double l, double a, const wxImage& imagem);
    void CodigoDeBarras(double x, double y, double l, double a, const wxString& texto); // Code 128

    double LarguraDoTexto(const wxString& texto, const Fonte& fonte) const;
    // O texto em linhas que cabem na largura, sem os espacos das pontas.
    std::vector<wxString> Quebrar(const wxString& texto, double largura, const Fonte& fonte) const;

    // ---- Mostrar

    // "escala" e quantos pontos do DC ha em um milimetro, e "origem", onde fica o canto do papel nele.
    void Desenhar(wxDC& dc, int pagina, double escala, const wxPoint& origem = wxPoint()) const;
    std::string PDF(void) const; // o arquivo. Lanca ERPException.

private:
    struct Elemento
    {
        enum class Tipo { Linha, Tracejada, Quadro, Cinza, Barra, Texto, Fundo, Imagem } tipo;
        double x, y, l, a; // na linha, "l" e "a" sao o outro ponto
        wxString texto;
        Fonte fonte = { 0 };
        Lado lado = Lado::Esquerda;
        size_t imagem = 0;
    };
    const wxString titulo;
    const double largura, altura;
    int atual = -1;
    std::vector<std::vector<Elemento>> paginas;
    std::vector<wxImage> imagens;
    const std::unique_ptr<wxPdfDocument> medidas; // so para medir os textos

    std::vector<Elemento>& Pagina(void);
};
