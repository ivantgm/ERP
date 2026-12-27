#include "Miniatura.h"
#include "ArquivoBanco.h"
#include "ClassException.h"
#include "ClassImagem.h"
#include <wx/dcbuffer.h>
#include <algorithm>

Miniatura::Miniatura(wxWindow* parent, const wxSize& minimo)
    : wxPanel(parent, wxID_ANY, wxDefaultPosition, minimo, wxBORDER_THEME)
{
    SetMinSize(minimo);
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    DisableFocusFromKeyboard();
    Bind(wxEVT_PAINT, &Miniatura::OnPaint, this);
    Bind(wxEVT_SIZE, [this](wxSizeEvent& event) {
        reduzida = wxBitmap();
        Refresh();
        event.Skip();
    });
}

void Miniatura::SetLerArquivo(std::function<wxString(const wxString&)> funcao)
{
    ler = std::move(funcao);
    lida = false;
    Refresh();
}

void Miniatura::SetConteudo(const wxString& novo)
{
    if (novo == conteudo) {
        return;
    }
    conteudo = novo;
    lida = false;
    Refresh();
}

void Miniatura::Ler(void)
{
    lida = true;
    imagem = wxImage();
    reduzida = wxBitmap();
    falha.clear();
    if (conteudo.empty() || (ArquivoBanco::Eh(conteudo) && !ler)) {
        return;
    }
    try {
        imagem = ClassImagem::DoHex(ArquivoBanco::Eh(conteudo) ? ler(conteudo) : conteudo);
    }
    catch (const ERPException& e) { // uma mensagem aqui apareceria a cada desenho
        falha = e.Mensagem();
    }
}

void Miniatura::OnPaint(wxPaintEvent&)
{
    wxAutoBufferedPaintDC dc(this);
    dc.SetBackground(wxBrush(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW)));
    dc.Clear();
    if (!lida) {
        Ler();
    }
    const wxSize area = GetClientSize() - FromDIP(wxSize(8, 8));
    if (area.x <= 0 || area.y <= 0) {
        return;
    }
    if (!imagem.IsOk()) {
        dc.SetFont(GetFont());
        dc.SetTextForeground(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        dc.DrawLabel(falha.empty() ? wxString("Sem imagem") : wxString(L"Não foi possível\nabrir a imagem"), GetClientRect(), wxALIGN_CENTER);
        return;
    }
    if (!reduzida.IsOk()) {
        const double escala = std::min({ 1.0, static_cast<double>(area.x) / imagem.GetWidth(), static_cast<double>(area.y) / imagem.GetHeight() });
        reduzida = wxBitmap(imagem.Scale(std::max(1, static_cast<int>(imagem.GetWidth() * escala)),
            std::max(1, static_cast<int>(imagem.GetHeight() * escala)), wxIMAGE_QUALITY_HIGH));
    }
    dc.DrawBitmap(reduzida, (GetClientSize().x - reduzida.GetWidth()) / 2, (GetClientSize().y - reduzida.GetHeight()) / 2, true);
}
