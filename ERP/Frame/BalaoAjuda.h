#pragma once

#include <wx/wx.h>
#include <wx/timer.h>
#include <wx/weakref.h>

// Tela que tem uma secao no manual. FrameBasico deriva dela.
class TelaComAjuda
{
public:
    virtual ~TelaComAjuda(void) = default;
    // Ancora em manual/manual.html.
    virtual wxString SecaoAjuda(void) const = 0;
};

// Balao do F1, com um texto curto e o botao Mais ajuda, que abre o manual no
// navegador. Nao tira o foco do campo, entao da para continuar digitando. Fecha
// ao mudar de campo, ao clicar fora, com Esc ou depois de um tempo.
class BalaoAjuda : public wxFrame
{
public:
    // Mostra perto da janela, ou no alto dela se for a tela inteira. Com o balao
    // deste campo ja aberto, abre o manual: F1 duas vezes dispensa o mouse.
    // secao vazia: sem o botao.
    static void Mostrar(wxWindow* janela, const wxString& titulo, const wxString& texto, const wxString& secao);

    // Ajuda da tela, quando nao ha um texto para o campo.
    static void MostrarDaTela(wxWindow* tela, const wxString& secao);

    // Devolve false se nao houver um balao aberto.
    static bool Fechar(void);

private:
    static wxWeakRef<BalaoAjuda> aberto;

    const wxString secao;
    wxWeakRef<wxWindow> foco; // o balao vale enquanto o foco nao sair daqui
    wxTimer relogio;
    int resta; // milissegundos

    BalaoAjuda(wxWindow* janela, const wxString& titulo, const wxString& texto, const wxString& secao);
    void Posicionar(const wxWindow* janela);
    void OnRelogio(wxTimerEvent& event);
    void MaisAjuda(void);
};
