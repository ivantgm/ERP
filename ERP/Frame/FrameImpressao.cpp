#include "FrameImpressao.h"
#include <wx/artprov.h>
#include <wx/dcbuffer.h>
#include <wx/filedlg.h>
#include <wx/print.h>
#include <wx/printdlg.h>
#include <algorithm>
#include <cmath>

static const int BORDA = 12, PASSO = 20; // em volta das paginas, e de cada rolagem
static const double MINIMA = 1.5, MAXIMA = 16; // de zoom
static const double BOBINA = 6; // o zoom da bobina ao abrir, que na largura da janela ficaria enorme
static const double NITIDEZ = 10; // pontos por milimetro em que a pagina e desenhada, antes de diminuir para a tela

FrameImpressao::FrameImpressao(wxWindow* parent, std::unique_ptr<ClassDesenho> desenho, const wxString& arquivo)
    : FrameBasico(parent, wxID_ANY, desenho->Titulo(), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX),
    desenho(std::move(desenho)), arquivo(arquivo)
{
    const auto botao = [&](wxSizer* sizer, const wxString& rotulo, const wxArtID& icone, std::function<void(void)> funcao) {
        wxButton* novo = new wxButton(this, wxID_ANY, rotulo);
        if (!icone.empty()) {
            novo->SetBitmap(wxArtProvider::GetBitmap(icone, wxART_BUTTON, wxSize(16, 16)));
        }
        novo->Bind(wxEVT_BUTTON, [this, funcao](wxCommandEvent&) {
            try {
                funcao();
            }
            catch (const ERPException& e) {
                wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
            }
            m_tela->SetFocus(); // para as setas e o PageDown rolarem
        });
        sizer->Add(novo, 0, wxALL, 4);
    };
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botao(botoes, "&Imprimir...", wxART_PRINT, [this] { Imprimir(); });
    botao(botoes, "&Salvar PDF...", wxART_FILE_SAVE_AS, [this] { SalvarPDF(); });
    botoes->AddSpacer(16);
    botao(botoes, "&Diminuir", wxART_MINUS, [this] { Zoom(escala / 1.25); });
    botao(botoes, "&Aumentar", wxART_PLUS, [this] { Zoom(escala * 1.25); });
    botao(botoes, "&Largura da janela", wxString(), [this] { na_largura = true; AjustarLargura(); });
    m_lblPagina = new wxStaticText(this, wxID_ANY, wxString::Format(L"Página 00 de %d", this->desenho->Paginas()));
    botoes->Add(m_lblPagina, 0, wxALIGN_CENTRE_VERTICAL | wxLEFT, 12);
    botoes->AddStretchSpacer();
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"), 0, wxALL, 4);

    m_tela = new wxScrolledCanvas(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL | wxHSCROLL | wxBORDER_THEME | wxWANTS_CHARS);
    m_tela->SetBackgroundStyle(wxBG_STYLE_PAINT);
    m_tela->SetScrollRate(PASSO, PASSO);
    m_tela->Bind(wxEVT_PAINT, &FrameImpressao::Pintar, this);
    m_tela->Bind(wxEVT_SIZE, [this](wxSizeEvent& event) {
        event.Skip();
        AjustarLargura();
        m_tela->Refresh();
    });
    m_tela->Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent& event) {
        if (event.ControlDown() && event.GetWheelRotation()) {
            Zoom(event.GetWheelRotation() > 0 ? escala * 1.1 : escala / 1.1);
        }
        else {
            event.Skip();
        }
    });

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 4);
    principal->Add(m_tela, 1, wxEXPAND);
    SetSizer(principal);
    const wxRect area = wxGetClientDisplayRect();
    SetSize(wxSize(std::min(area.width, FromDIP(900)), std::min(area.height, FromDIP(960))));
    CentreOnParent();
    m_tela->SetFocus();
}

// ---- Tela

wxSize FrameImpressao::TamanhoDaPagina(void) const
{
    return wxSize(static_cast<int>(std::lround(desenho->Largura() * escala)), static_cast<int>(std::lround(desenho->Altura() * escala)));
}

int FrameImpressao::AltoDaPagina(int pagina) const
{
    return BORDA + pagina * (TamanhoDaPagina().y + BORDA);
}

void FrameImpressao::AjustarLargura(void)
{
    if (na_largura) {
        // Com a barra de rolagem sempre descontada, para ela nao aparecer e sumir sem parar.
        const int largura = m_tela->GetSize().x - wxSystemSettings::GetMetric(wxSYS_VSCROLL_X, m_tela) - 2 * BORDA - 6;
        Zoom(desenho->EhBobina() ? std::min(FromDIP(static_cast<int>(BOBINA * 10)) / 10.0, largura / desenho->Largura()) : largura / desenho->Largura());
        na_largura = true;
    }
}

void FrameImpressao::Zoom(double nova)
{
    na_largura = false;
    nova = std::max(MINIMA, std::min(MAXIMA, nova));
    if (nova == escala) {
        return;
    }
    const int antes = escala > 0 ? AltoDaPagina(desenho->Paginas()) : 1, rolado = m_tela->GetViewStart().y * PASSO;
    escala = nova;
    paginas.assign(desenho->Paginas(), wxBitmap());
    const int altura = AltoDaPagina(desenho->Paginas());
    m_tela->SetVirtualSize(TamanhoDaPagina().x + 2 * BORDA, altura);
    m_tela->Scroll(-1, static_cast<int>(std::lround(static_cast<double>(rolado) * altura / antes / PASSO))); // no mesmo lugar do papel
    m_tela->Refresh();
}

// Desenhada maior e diminuida: a letra pequena fica legivel, e cada texto, no lugar em que sai no papel.
const wxBitmap& FrameImpressao::Pagina(int pagina)
{
    wxBitmap& pronta = paginas[pagina];
    if (!pronta.IsOk()) {
        const int vezes = std::max(1, static_cast<int>(std::ceil(NITIDEZ / escala)));
        const wxSize tamanho = TamanhoDaPagina();
        wxBitmap grande(tamanho * vezes, 24);
        {
            wxMemoryDC dc(grande);
            dc.SetBackground(*wxWHITE_BRUSH);
            dc.Clear();
            desenho->Desenhar(dc, pagina, escala * vezes);
        }
        pronta = vezes == 1 ? grande : wxBitmap(grande.ConvertToImage().ShrinkBy(vezes, vezes));
    }
    return pronta;
}

void FrameImpressao::Pintar(wxPaintEvent&)
{
    wxAutoBufferedPaintDC dc(m_tela);
    dc.SetBackground(wxBrush(wxColour(150, 150, 150)));
    dc.Clear();
    m_tela->DoPrepareDC(dc);
    const wxPoint inicio = m_tela->CalcUnscrolledPosition(wxPoint());
    const wxSize janela = m_tela->GetClientSize(), tamanho = TamanhoDaPagina();
    const int x = std::max(BORDA, (janela.x - tamanho.x) / 2);
    for (int i = 0; i < desenho->Paginas(); i++) {
        const int y = AltoDaPagina(i);
        if (y < inicio.y + janela.y && y + tamanho.y > inicio.y) {
            dc.DrawBitmap(Pagina(i), x, y);
        }
    }
    MostrarPagina();
}

void FrameImpressao::MostrarPagina(void)
{
    const int meio = m_tela->CalcUnscrolledPosition(wxPoint()).y + m_tela->GetClientSize().y / 2;
    int pagina = 1;
    while (pagina < desenho->Paginas() && AltoDaPagina(pagina) < meio) {
        pagina++;
    }
    const wxString texto = wxString::Format(L"Página %d de %d", pagina, desenho->Paginas());
    if (m_lblPagina->GetLabel() != texto) {
        m_lblPagina->SetLabel(texto);
    }
}

// ---- Papel e PDF

namespace {
    class Impressao : public wxPrintout
    {
    public:
        explicit Impressao(const ClassDesenho& desenho) : wxPrintout(desenho.Titulo()), desenho(desenho) {}
        bool HasPage(int pagina) override { return pagina >= 1 && pagina <= Quantas(); }
        void GetPageInfo(int* minima, int* maxima, int* de, int* ate) override
        {
            *minima = *de = 1;
            *maxima = *ate = Quantas();
        }
        void OnPreparePrinting(void) override
        {
            int altos = 0;
            GetPPIPrinter(&pontos, &altos);
            GetPageSizePixels(&largura, &altura); // onde a impressora consegue imprimir, a partir do 0
            folhas.clear();
            if (pontos <= 0 || largura <= 0 || altura <= 0) {
                return;
            }
            const double margem = desenho.Margem(), l = desenho.Largura() - 2 * margem, a = desenho.Altura() - 2 * margem;
            escala = std::min(pontos / 25.4, (largura - 1) / l); // em um papel menor, diminui
            if (!desenho.EhBobina()) {
                escala = std::min(escala, (altura - 1) / a);
            }
            for (int pagina = 0; pagina < desenho.Paginas(); pagina++) {
                double inicio = 0;
                for (const double fim : desenho.EhBobina() ? desenho.Partes(pagina, (altura - 1) / escala) : std::vector<double>{ desenho.Altura() }) {
                    folhas.push_back({ pagina, inicio, fim });
                    inicio = fim;
                }
            }
        }
        bool OnPrintPage(int pagina) override
        {
            wxDC* const dc = GetDC();
            if (!dc || pagina < 1 || pagina > static_cast<int>(folhas.size())) {
                return false;
            }
            const Folha& folha = folhas[pagina - 1];
            const wxRect papel = GetPaperRectPixels();
            const double margem = desenho.Margem();
            const auto comeco = [&](int do_papel, int tamanho, int cabe, double usa) { // no meio do papel, sem perder nenhum lado
                return std::max(0.0, std::min(cabe - 1 - usa * escala, do_papel + (tamanho - usa * escala) / 2)) - margem * escala;
            };
            const int x = static_cast<int>(std::lround(comeco(papel.x, papel.width, largura, desenho.Largura() - 2 * margem)));
            if (desenho.EhBobina()) { // do alto do papel, so a parte desta folha
                const wxDCClipper parte(*dc, 0, 0, largura, static_cast<int>(std::lround((folha.fim - folha.inicio) * escala)));
                desenho.Desenhar(*dc, folha.pagina, escala, wxPoint(x, -static_cast<int>(std::lround(folha.inicio * escala))));
            }
            else {
                desenho.Desenhar(*dc, folha.pagina, escala, wxPoint(x, static_cast<int>(std::lround(comeco(papel.y, papel.height, altura,
                    desenho.Altura() - 2 * margem)))));
            }
            return true;
        }

    private:
        struct Folha
        {
            int pagina;
            double inicio, fim; // a parte dela, em mm
        };
        // Sem a janela de impressao, o wxWidgets pergunta antes do OnPreparePrinting(), e zero para o programa.
        int Quantas(void) const { return folhas.empty() ? desenho.Paginas() : static_cast<int>(folhas.size()); }
        const ClassDesenho& desenho;
        std::vector<Folha> folhas;
        int pontos = 0, largura = 0, altura = 0;
        double escala = 1;
    };
}

void FrameImpressao::Imprimir(void)
{
    // A impressora continua escolhida ate fechar o ERP. A do caixa e outra.
    static wxPrintDialogData da_folha, da_bobina;
    static const bool iniciada = [] {
        da_folha.GetPrintData().SetPaperId(wxPAPER_A4);
        return true;
    }();
    wxUnusedVar(iniciada);
    wxPrintDialogData& escolhas = desenho->EhBobina() ? da_bobina : da_folha;
    if (desenho->EhBobina()) { // uma folha do tamanho da nota. A impressora que nao aceitar usa o papel dela, e a nota vai em partes
        escolhas.GetPrintData().SetPaperId(wxPAPER_NONE);
        escolhas.GetPrintData().SetPaperSize(wxSize(static_cast<int>(desenho->Largura()), static_cast<int>(std::ceil(desenho->Altura()))));
    }
    wxPrinter impressora(&escolhas);
    Impressao impressao(*desenho);
    if (impressora.Print(this, &impressao, true)) {
        escolhas.SetPrintData(impressora.GetPrintDialogData().GetPrintData());
    }
    else if (wxPrinter::GetLastError() == wxPRINTER_ERROR) {
        throw ERPException(L"Não foi possível imprimir. Confira se a impressora está ligada e instalada neste computador.");
    }
}

void FrameImpressao::SalvarPDF(void)
{
    wxFileDialog dialogo(this, "Salvar PDF", wxEmptyString, arquivo, "Arquivo PDF (*.pdf)|*.pdf", wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (dialogo.ShowModal() == wxID_OK) {
        SalvarArquivo(dialogo.GetPath(), desenho->PDF());
    }
}
