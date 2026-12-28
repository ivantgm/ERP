#pragma once

#include "FrameBasico.h"
#include <wx/timer.h>
#include <functional>
#include <future>

// Janela que segura o programa enquanto uma tarefa demorada roda em outra thread, como a resposta da Sefaz. Quem usa
// so chama Esperar(). Ela nao tem como ser fechada: quem sabe quanto esperar e a tarefa.
class FrameEspera : public FrameBasico<wxDialog>
{
public:
    // So volta quando a tarefa terminar, e lanca de novo o que ela lancar. A tarefa nao pode mexer no banco nem na
    // tela. Se ela for rapida, a janela nem aparece.
    static void Esperar(wxWindow* parent, const wxString& texto, const std::function<void(void)>& tarefa);

private:
    std::future<void>& tarefa;
    wxTimer timer;
    const wxDateTime inicio = wxDateTime::Now();
    wxGauge* m_gauge;
    wxStaticText* m_lblTempo;

    FrameEspera(wxWindow* parent, const wxString& texto, std::future<void>& tarefa);
    void Conferir(void);
};
