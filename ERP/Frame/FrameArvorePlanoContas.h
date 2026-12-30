#pragma once

#include "ClassDatabase.h"
#include "FrameBasico.h"
#include <wx/treectrl.h>
#include <map>
#include <memory>

// O plano de contas em arvore, para escolher uma conta. As que ficam abaixo de cada uma so
// sao lidas quando a pessoa a abre.
class FrameArvorePlanoContas : public FrameBasico<wxDialog>
{
public:
    // Abre com a conta "atual" escolhida, se informada. Lanca ERPException se nao houver nenhuma.
    FrameArvorePlanoContas(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& atual);

    // Id da conta escolhida, depois de um ShowModal() que devolveu wxID_OK.
    wxString Chave(void) const;

private:
    std::shared_ptr<ClassDatabase> database;
    std::map<wxTreeItemIdValue, wxString> ids; // de cada conta que ja foi lida
    wxTreeCtrl* m_arvore;

    void LerAbaixo(const wxTreeItemId& item); // so na primeira vez
    void Mostrar(const wxString& id);         // abre as de cima dela e a escolhe
};
