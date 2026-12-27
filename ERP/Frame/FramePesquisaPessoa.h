#pragma once

#include "FramePesquisa.h"

// Pesquisa de pessoas. Mostra tambem o telefone, o e-mail e o municipio padrao.
class FramePesquisaPessoa : public FramePesquisa
{
public:
    FramePesquisaPessoa(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisaPessoa(parent, "pessoa", database) {}

protected:
    // Para os cadastros que herdam de pessoa.
    FramePesquisaPessoa(wxWindow* parent, const wxString& layout, std::shared_ptr<ClassDatabase> database)
        : FramePesquisa(parent, layout, database)
    {
        SetSize(FromDIP(wxSize(900, 480))); // tem mais colunas que as outras
        CentreOnParent();
    }
};
