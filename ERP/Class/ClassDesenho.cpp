#include "ClassDesenho.h"
#include "ClassException.h"
#include "ClassQRCode.h"
#include <wx/log.h>
#include <wx/mstream.h>
#include <wx/pdfdocument.h>
#include <wx/tokenzr.h>
#include <algorithm>
#include <cmath>
#include <map>

static const double LINHA = 0.12;   // espessura, em mm
static const double SUBIDA = 0.88;  // da Times: do alto da linha ate a base das letras, em relacao ao tamanho dela
static const double MENOR = 0.6;    // ate quanto um texto diminui para caber
static const double PONTO = 25.4 / 72; // em mm
static const int LADO_IMAGEM = 800; // em pontos. Mais que isso so deixa o PDF pesado
static const double PONTO_TERMICO = 0.125; // em mm: 8 por mm, os 203 por polegada das impressoras de caixa
static const int CINZA = 232, CINZA_FUNDO = 222;

static std::unique_ptr<wxPdfDocument> NovoPDF(double largura, double altura)
{
    auto pdf = std::make_unique<wxPdfDocument>(altura >= largura ? wxPORTRAIT : wxLANDSCAPE, std::min(largura, altura), std::max(largura, altura), "mm");
    pdf->SetMargins(0, 0, 0);
    pdf->SetAutoPageBreak(false);
    pdf->SetLineWidth(LINHA);
    return pdf;
}

void ClassDesenho::PorFonte(wxPdfDocument& pdf, const Fonte& fonte) const
{
    if (!pdf.SetFont(bobina ? "Helvetica" : "Times", fonte.negrito ? "B" : "", fonte.pontos)) {
        throw ERPException(L"A fonte do documento não pôde ser usada no PDF.");
    }
}

ClassDesenho::ClassDesenho(const wxString& titulo)
    : titulo(titulo), largura(210), altura(297), margem(MARGEM), bobina(false), medidas(NovoPDF(largura, altura))
{
}

// A cabeca da impressora e mais estreita que o papel: imprime 72 mm no de 80, e 48 no de 58.
ClassDesenho::ClassDesenho(const wxString& titulo, int bobina)
    : titulo(titulo), largura(bobina), altura(297), margem(bobina < 70 ? 5 : 4), bobina(true), medidas(NovoPDF(largura, altura))
{
}

ClassDesenho::~ClassDesenho(void) = default;

// ---- Montar

void ClassDesenho::NovaPagina(void)
{
    paginas.emplace_back();
    atual = Paginas() - 1;
}

std::vector<ClassDesenho::Elemento>& ClassDesenho::Pagina(void)
{
    if (paginas.empty()) {
        NovaPagina();
    }
    return paginas.at(atual);
}

void ClassDesenho::Linha(double x1, double y1, double x2, double y2, bool tracejada)
{
    Pagina().push_back({ tracejada ? Elemento::Tipo::Tracejada : Elemento::Tipo::Linha, x1, y1, x2, y2 });
}

void ClassDesenho::Quadro(double x, double y, double l, double a, bool cinza)
{
    Pagina().push_back({ cinza ? Elemento::Tipo::Cinza : Elemento::Tipo::Quadro, x, y, l, a });
}

double ClassDesenho::LarguraDoTexto(const wxString& texto, const Fonte& fonte) const
{
    PorFonte(*medidas, fonte);
    return medidas->GetStringWidth(texto);
}

void ClassDesenho::Texto(double x, double y, double l, const wxString& texto, const Fonte& fonte, Lado lado)
{
    if (texto.empty()) {
        return;
    }
    const double ocupa = LarguraDoTexto(texto, fonte);
    Fonte usada = fonte;
    wxString cabe = texto;
    if (ocupa > l) {
        usada.pontos = std::max(fonte.pontos * MENOR, fonte.pontos * l / ocupa * 0.995);
        while (cabe.length() > 1 && LarguraDoTexto(cabe, usada) > l) {
            cabe = cabe.Left(cabe.length() - (cabe.EndsWith("...") ? 4 : 1)).Trim() + "...";
        }
    }
    // O menor fica na mesma base do tamanho normal.
    Pagina().push_back({ Elemento::Tipo::Texto, x, y + fonte.pontos * PONTO * SUBIDA, l, 0, cabe, usada, lado });
}

void ClassDesenho::Fundo(double y, const wxString& texto, double pontos)
{
    const Fonte fonte = { pontos, true };
    const double cabe = largura - 20, ocupa = LarguraDoTexto(texto, fonte);
    const Fonte usada = { ocupa > cabe ? pontos * cabe / ocupa : pontos, true };
    std::vector<Elemento>& pagina = Pagina();
    pagina.insert(pagina.begin(), { Elemento::Tipo::Fundo, 10, y + usada.pontos * PONTO * SUBIDA, cabe, 0, texto, usada, Lado::Centro });
}

void ClassDesenho::Imagem(double x, double y, double l, double a, const wxImage& imagem)
{
    const double escala = std::min(l / imagem.GetWidth(), a / imagem.GetHeight());
    const double cabe_l = imagem.GetWidth() * escala, cabe_a = imagem.GetHeight() * escala;
    wxImage usada = imagem.Copy();
    const int lado = std::max(usada.GetWidth(), usada.GetHeight());
    if (lado > LADO_IMAGEM) {
        usada.Rescale(std::max(1, usada.GetWidth() * LADO_IMAGEM / lado), std::max(1, usada.GetHeight() * LADO_IMAGEM / lado), wxIMAGE_QUALITY_HIGH);
    }
    // O papel e branco: a transparencia vira branco, e nem a impressora nem o PDF precisam saber dela.
    if (usada.HasMask()) {
        usada.InitAlpha();
    }
    if (usada.HasAlpha()) {
        unsigned char* cor = usada.GetData();
        const unsigned char* alfa = usada.GetAlpha();
        for (size_t i = 0; i < static_cast<size_t>(usada.GetWidth()) * usada.GetHeight(); i++) {
            for (size_t j = i * 3; j < i * 3 + 3; j++) {
                cor[j] = static_cast<unsigned char>((cor[j] * alfa[i] + 255 * (255 - alfa[i])) / 255);
            }
        }
        usada.ClearAlpha();
    }
    imagens.push_back(usada);
    Pagina().push_back({ Elemento::Tipo::Imagem, x + (l - cabe_l) / 2, y + (a - cabe_a) / 2, cabe_l, cabe_a, wxString(), { 0 }, Lado::Esquerda,
        imagens.size() - 1 });
}

// Largura das barras e dos espacos de cada simbolo, na ordem do valor dele. O ultimo e o fim.
static const char* const CODE128[] = { "212222", "222122", "222221", "121223", "121322", "131222", "122213", "122312", "132212", "221213", "221312",
    "231212", "112232", "122132", "122231", "113222", "123122", "123221", "223211", "221132", "221231", "213212", "223112", "312131", "311222",
    "321122", "321221", "312212", "322112", "322211", "212123", "212321", "232121", "111323", "131123", "131321", "112313", "132113", "132311",
    "211313", "231113", "231311", "112133", "112331", "132131", "113123", "113321", "133121", "313121", "211331", "231131", "213113", "213311",
    "213131", "311123", "311321", "331121", "312113", "312311", "332111", "314111", "221411", "431111", "111224", "111422", "121124", "121421",
    "141122", "141221", "112214", "112412", "122114", "122411", "142112", "142211", "241211", "221114", "413111", "241112", "134111", "111242",
    "121142", "121241", "114212", "124112", "124211", "411212", "421112", "421211", "212141", "214121", "412121", "111143", "111341", "131141",
    "114113", "114311", "411113", "411311", "113141", "114131", "311141", "411131", "211412", "211214", "211232", "2331112" };
static const int PASSAR_PARA_C = 99, PASSAR_PARA_B = 100, INICIO_B = 104, INICIO_C = 105, FIM = 106;

// No conjunto C, dois algarismos ocupam um simbolo; no B, vai um caractere em cada um. A chave de quem tem letras no
// CNPJ usa os dois.
static std::vector<int> SimbolosCode128(const wxString& texto)
{
    const auto numeros = [&](size_t i) { // seguidos, a partir daqui
        size_t quantos = 0;
        while (i + quantos < texto.length() && texto[i + quantos] >= '0' && texto[i + quantos] <= '9') {
            quantos++;
        }
        return quantos;
    };
    bool dois = numeros(0) >= 4;
    std::vector<int> simbolos = { dois ? INICIO_C : INICIO_B };
    for (size_t i = 0; i < texto.length();) {
        const size_t quantos = numeros(i);
        if (dois ? quantos < 2 : quantos >= 4 && quantos % 2 == 0) {
            dois = !dois;
            simbolos.push_back(dois ? PASSAR_PARA_C : PASSAR_PARA_B);
        }
        const auto letra = [&](size_t posicao) { return static_cast<int>(texto[posicao].GetValue()); };
        if (!dois && (letra(i) < 32 || letra(i) > 126)) {
            throw ERPException(L"Este texto não pode virar um código de barras.");
        }
        simbolos.push_back(dois ? (letra(i) - '0') * 10 + letra(i + 1) - '0' : letra(i) - 32);
        i += dois ? 2 : 1;
    }
    int soma = simbolos[0];
    for (size_t i = 1; i < simbolos.size(); i++) {
        soma += static_cast<int>(i) * simbolos[i];
    }
    simbolos.push_back(soma % 103);
    simbolos.push_back(FIM);
    return simbolos;
}

void ClassDesenho::CodigoDeBarras(double x, double y, double l, double a, const wxString& texto)
{
    const std::vector<int> simbolos = SimbolosCode128(texto);
    const double modulo = l / (simbolos.size() * 11 + 2); // o do fim tem 13
    for (const int simbolo : simbolos) {
        bool barra = true;
        for (const char* parte = CODE128[simbolo]; *parte; parte++) {
            const double tamanho = (*parte - '0') * modulo;
            if (barra) {
                Pagina().push_back({ Elemento::Tipo::Barra, x, y, tamanho, a });
            }
            x += tamanho;
            barra = !barra;
        }
    }
}

double ClassDesenho::LadoDoQRCode(double lado, const wxString& texto)
{
    const int quantos = ClassQRCode(texto.utf8_string()).Lado();
    return quantos * std::max(3.0, std::ceil(lado / quantos / PONTO_TERMICO - 0.001)) * PONTO_TERMICO;
}

double ClassDesenho::QRCode(double x, double y, double lado, const wxString& texto)
{
    const ClassQRCode qrcode(texto.utf8_string());
    const int quantos = qrcode.Lado();
    const double inteiro = LadoDoQRCode(lado, texto), modulo = inteiro / quantos;
    std::vector<Elemento>& pagina = Pagina();
    for (int i = 0; i < quantos; i++) {
        for (int j = 0; j < quantos; j++) {
            int fim = j;
            while (fim < quantos && qrcode.Preto(i, fim)) {
                fim++;
            }
            if (fim > j) { // os vizinhos da linha, juntos
                pagina.push_back({ Elemento::Tipo::Barra, x + j * modulo, y + i * modulo, (fim - j) * modulo, modulo });
                j = fim;
            }
        }
    }
    pagina.push_back({ Elemento::Tipo::Inteiro, x, y, inteiro, inteiro });
    return inteiro;
}

std::vector<wxString> ClassDesenho::Quebrar(const wxString& texto, double largura, const Fonte& fonte) const
{
    std::vector<wxString> linhas;
    for (const wxString& paragrafo : wxStringTokenize(texto, "\n", wxTOKEN_RET_EMPTY)) {
        wxString linha;
        for (wxString palavra : wxStringTokenize(paragrafo, " \t\r", wxTOKEN_STRTOK)) {
            const wxString junto = linha.empty() ? palavra : linha + " " + palavra;
            if (LarguraDoTexto(junto, fonte) <= largura) {
                linha = junto;
                continue;
            }
            if (!linha.empty()) {
                linhas.push_back(linha);
            }
            while (LarguraDoTexto(palavra, fonte) > largura && palavra.length() > 1) { // maior que a linha inteira
                size_t cabe = palavra.length() - 1;
                while (cabe > 1 && LarguraDoTexto(palavra.Left(cabe), fonte) > largura) {
                    cabe--;
                }
                linhas.push_back(palavra.Left(cabe));
                palavra = palavra.Mid(cabe);
            }
            linha = palavra;
        }
        linhas.push_back(linha);
    }
    while (!linhas.empty() && linhas.back().empty()) {
        linhas.pop_back();
    }
    return linhas;
}

// ---- Mostrar

std::vector<double> ClassDesenho::Partes(int pagina, double maximo) const
{
    std::vector<std::pair<double, double>> inteiros; // de onde ate onde nao pode cortar
    for (const Elemento& e : paginas.at(pagina)) {
        const double corpo = e.fonte.pontos * PONTO;
        if (e.tipo == Elemento::Tipo::Texto) {
            inteiros.push_back({ e.y - corpo * SUBIDA, e.y + corpo * (1.15 - SUBIDA) });
        }
        else if (e.tipo != Elemento::Tipo::Fundo && e.tipo != Elemento::Tipo::Barra) {
            inteiros.push_back(e.tipo == Elemento::Tipo::Linha || e.tipo == Elemento::Tipo::Tracejada ? std::make_pair(std::min(e.y, e.a), std::max(e.y, e.a)) :
                std::make_pair(e.y, e.y + e.a));
        }
    }
    std::vector<double> partes;
    double inicio = 0, fim = 0; // sem a margem de baixo, que sozinha seria uma folha em branco
    for (const auto& inteiro : inteiros) {
        fim = std::max(fim, inteiro.second);
    }
    while (fim - inicio > maximo) {
        double corte = inicio + maximo;
        for (bool mudou = true; mudou;) { // sobe ate passar entre eles
            mudou = false;
            for (const auto& inteiro : inteiros) {
                if (inteiro.first < corte && inteiro.second > corte) {
                    corte = inteiro.first;
                    mudou = true;
                }
            }
        }
        if (corte <= inicio + 1) { // um so ocupa a parte toda
            corte = inicio + maximo;
        }
        partes.push_back(corte);
        inicio = corte;
    }
    partes.push_back(altura);
    return partes;
}

void ClassDesenho::Desenhar(wxDC& dc, int pagina, double escala, const wxPoint& origem) const
{
    const auto px = [&](double mm) { return static_cast<int>(std::lround(mm * escala)); };
    const auto x = [&](double mm) { return origem.x + px(mm); };
    const auto y = [&](double mm) { return origem.y + px(mm); };
    const int espessura = std::max(1, px(LINHA));
    const wxPen preta(*wxBLACK, espessura), tracejada(*wxBLACK, espessura, wxPENSTYLE_SHORT_DASH);
    const wxBrush cinza(wxColour(CINZA, CINZA, CINZA));
    std::map<std::pair<int, bool>, wxFont> fontes;
    dc.SetBackgroundMode(wxBRUSHSTYLE_TRANSPARENT);
    for (const Elemento& e : paginas.at(pagina)) {
        // As pontas sao arredondadas, e nao o tamanho: assim os quadros vizinhos dividem a mesma linha.
        const int l = x(e.x + e.l) - x(e.x), a = y(e.y + e.a) - y(e.y);
        switch (e.tipo) {
        case Elemento::Tipo::Linha:
        case Elemento::Tipo::Tracejada:
            dc.SetPen(e.tipo == Elemento::Tipo::Linha ? preta : tracejada);
            dc.DrawLine(x(e.x), y(e.y), x(e.l), y(e.a));
            break;
        case Elemento::Tipo::Quadro:
        case Elemento::Tipo::Cinza:
            dc.SetPen(preta);
            dc.SetBrush(e.tipo == Elemento::Tipo::Cinza ? cinza : *wxTRANSPARENT_BRUSH);
            dc.DrawRectangle(x(e.x), y(e.y), l + 1, a + 1);
            break;
        case Elemento::Tipo::Barra:
            dc.SetPen(*wxTRANSPARENT_PEN);
            dc.SetBrush(*wxBLACK_BRUSH);
            dc.DrawRectangle(x(e.x), y(e.y), std::max(1, l), a);
            break;
        case Elemento::Tipo::Inteiro:
            break;
        case Elemento::Tipo::Imagem:
            dc.DrawBitmap(wxBitmap(imagens[e.imagem].Scale(std::max(1, l), std::max(1, a), wxIMAGE_QUALITY_HIGH)), x(e.x), y(e.y));
            break;
        case Elemento::Tipo::Texto:
        case Elemento::Tipo::Fundo: {
            const int tamanho = std::max(1, px(e.fonte.pontos * PONTO));
            wxFont& fonte = fontes[{ tamanho, e.fonte.negrito }];
            if (!fonte.IsOk()) {
                fonte = wxFont(wxFontInfo(wxSize(0, tamanho)).Family(bobina ? wxFONTFAMILY_SWISS : wxFONTFAMILY_ROMAN).FaceName(bobina ? "Arial" : "Times New Roman").Bold(e.fonte.negrito));
            }
            dc.SetFont(fonte);
            dc.SetTextForeground(e.tipo == Elemento::Tipo::Fundo ? wxColour(CINZA_FUNDO, CINZA_FUNDO, CINZA_FUNDO) : *wxBLACK);
            wxCoord ocupa = 0, alto = 0, descida = 0;
            dc.GetTextExtent(e.texto, &ocupa, &alto, &descida);
            const int sobra = l - ocupa;
            dc.DrawText(e.texto, x(e.x) + (e.lado == Lado::Esquerda ? 0 : e.lado == Lado::Direita ? sobra : sobra / 2), y(e.y) - (alto - descida));
            break;
        }
        }
    }
}

std::string ClassDesenho::PDF(void) const
{
    const wxLogNull sem_log; // a falha vira exception
    const std::unique_ptr<wxPdfDocument> pdf = NovoPDF(largura, altura);
    pdf->SetTitle(titulo);
    pdf->SetCreator("MILIOGO:ERP");
    wxPdfArrayDouble traco;
    traco.Add(1);
    traco.Add(1);
    const wxPdfLineStyle inteira(LINHA, wxPDF_LINECAP_BUTT, wxPDF_LINEJOIN_MITER, wxPdfArrayDouble(), 0, wxPdfColour(static_cast<unsigned char>(0)));
    const wxPdfLineStyle tracejada(LINHA, wxPDF_LINECAP_BUTT, wxPDF_LINEJOIN_MITER, traco, 0, wxPdfColour(static_cast<unsigned char>(0)));
    for (const std::vector<Elemento>& pagina : paginas) {
        pdf->AddPage();
        pdf->SetLineStyle(inteira);
        for (const Elemento& e : pagina) {
            switch (e.tipo) {
            case Elemento::Tipo::Linha:
                pdf->Line(e.x, e.y, e.l, e.a);
                break;
            case Elemento::Tipo::Tracejada:
                pdf->SetLineStyle(tracejada);
                pdf->Line(e.x, e.y, e.l, e.a);
                pdf->SetLineStyle(inteira);
                break;
            case Elemento::Tipo::Quadro:
                pdf->Rect(e.x, e.y, e.l, e.a);
                break;
            case Elemento::Tipo::Cinza:
                pdf->SetFillColour(static_cast<unsigned char>(CINZA));
                pdf->Rect(e.x, e.y, e.l, e.a, wxPDF_STYLE_FILLDRAW);
                break;
            case Elemento::Tipo::Barra:
                pdf->SetFillColour(static_cast<unsigned char>(0));
                pdf->Rect(e.x, e.y, e.l, e.a, wxPDF_STYLE_FILL);
                break;
            case Elemento::Tipo::Inteiro:
                break;
            case Elemento::Tipo::Imagem:
                if (!pdf->Image(wxString::Format("imagem%d", static_cast<int>(e.imagem)), imagens[e.imagem], e.x, e.y, e.l, e.a)) {
                    throw ERPException(L"O logotipo não pôde ser posto no PDF.");
                }
                break;
            case Elemento::Tipo::Texto:
            case Elemento::Tipo::Fundo: {
                PorFonte(*pdf, e.fonte);
                pdf->SetTextColour(static_cast<unsigned char>(e.tipo == Elemento::Tipo::Fundo ? CINZA_FUNDO : 0));
                const double sobra = e.lado == Lado::Esquerda ? 0 : e.l - pdf->GetStringWidth(e.texto);
                pdf->Text(e.x + (e.lado == Lado::Centro ? sobra / 2 : sobra), e.y, e.texto);
                break;
            }
            }
        }
    }
    const wxMemoryOutputStream& saida = pdf->CloseAndGetBuffer();
    std::string arquivo(static_cast<size_t>(saida.GetLength()), '\0');
    if (arquivo.empty() || saida.CopyTo(&arquivo[0], arquivo.size()) != arquivo.size()) {
        throw ERPException(L"Não foi possível montar o PDF.");
    }
    return arquivo;
}
