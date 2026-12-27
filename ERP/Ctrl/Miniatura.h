#pragma once

#include <wx/wx.h>
#include <functional>

// Mostra uma imagem, reduzida para caber. A que ainda esta no banco (ver ArquivoBanco) so e lida
// na hora de desenhar: em uma aba fechada, nunca.
class Miniatura : public wxPanel
{
public:
    Miniatura(wxWindow* parent, const wxSize& minimo);

    // Busca o conteudo, em hexadecimal, do que esta no banco.
    void SetLerArquivo(std::function<wxString(const wxString&)> funcao);
    // O endereco no banco ou o conteudo em hexadecimal; vazio, sem imagem.
    void SetConteudo(const wxString& conteudo);

private:
    std::function<wxString(const wxString&)> ler;
    wxString conteudo;
    bool lida = false;
    wxImage imagem;
    wxBitmap reduzida; // do tamanho da janela
    wxString falha;

    void Ler(void);
    void OnPaint(wxPaintEvent& event);
};
