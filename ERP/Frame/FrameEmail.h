#pragma once

#include "ClassEmail.h"
#include "FrameBasico.h"
#include <wx/checklst.h>
#include <functional>

// Mostra um e-mail pronto, para conferir, mudar e enviar.
class FrameEmail : public FrameBasico<wxDialog>
{
public:
    using Acao = std::function<void(wxWindow* janela, const ClassEmail::Mensagem& mensagem)>; // "janela" e esta

    // Fecha quando "enviar" voltar. Se ela lancar ERPException, o e-mail continua na tela.
    FrameEmail(wxWindow* parent, const ClassEmail::Mensagem& mensagem, const Acao& enviar);

private:
    const std::vector<ClassEmail::Anexo> anexos;
    const Acao enviar;
    wxTextCtrl* m_txtPara;
    wxTextCtrl* m_txtAssunto;
    wxTextCtrl* m_txtTexto;
    wxCheckListBox* m_anexos;

    void Enviar(void);
};
