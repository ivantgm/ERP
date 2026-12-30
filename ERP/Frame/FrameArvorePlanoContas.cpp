#include "FrameArvorePlanoContas.h"
#include <set>
#include <vector>

FrameArvorePlanoContas::FrameArvorePlanoContas(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& atual)
    : FrameBasico(parent, wxID_ANY, L"Árvore - Plano de contas", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    database(database)
{
    m_arvore = new wxTreeCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(520, 420)),
        wxTR_HAS_BUTTONS | wxTR_LINES_AT_ROOT | wxTR_HIDE_ROOT | wxTR_SINGLE);
    wxButton* selecionar = new wxButton(this, wxID_OK, "&Selecionar");
    selecionar->SetDefault();

    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->AddStretchSpacer();
    botoes->Add(selecionar);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"), 0, wxLEFT, 8);
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_arvore, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    SetSizerAndFit(principal);

    const wxTreeItemId raiz = m_arvore->AddRoot(wxEmptyString);
    LerAbaixo(raiz);
    if (m_arvore->GetChildrenCount(raiz, false) == 0) {
        throw ERPException(L"Ainda não há registros em \"Plano de contas\".");
    }
    m_arvore->Bind(wxEVT_TREE_ITEM_EXPANDING, [this](wxTreeEvent& event) {
        try {
            LerAbaixo(event.GetItem());
        }
        catch (const ERPException& e) {
            event.Veto();
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    });
    // Enter ou dois cliques.
    m_arvore->Bind(wxEVT_TREE_ITEM_ACTIVATED, [this](wxTreeEvent&) { EndModal(wxID_OK); });
    Mostrar(atual);
    m_arvore->SetFocus();
    CentreOnParent();
}

wxString FrameArvorePlanoContas::Chave(void) const
{
    const auto conta = ids.find(m_arvore->GetSelection().GetID());
    return conta == ids.end() ? wxString() : conta->second;
}

void FrameArvorePlanoContas::LerAbaixo(const wxTreeItemId& item)
{
    if (m_arvore->GetChildrenCount(item, false) > 0) {
        return;
    }
    const auto conta = ids.find(item.GetID());
    // O tamanho antes do codigo deixa a 10 depois da 9.
    const DataSet dados = database->Execute("SELECT id, codigo, nome, (SELECT COUNT(*) FROM plano_contas abaixo"
        " WHERE abaixo.u_delete IS NULL AND abaixo.id_pai = conta.id) FROM plano_contas conta WHERE conta.u_delete IS NULL AND " +
        (conta == ids.end() ? wxString("conta.id_pai IS NULL") : "conta.id_pai = " + database->Escapar(conta->second)) +
        " ORDER BY LENGTH(codigo), codigo");
    for (const auto& linha : dados.linhas) {
        const wxTreeItemId novo = m_arvore->AppendItem(item, linha[1] + "  " + linha[2]);
        ids[novo.GetID()] = linha[0];
        m_arvore->SetItemHasChildren(novo, linha[3] != "0");
    }
}

void FrameArvorePlanoContas::Mostrar(const wxString& id)
{
    std::vector<wxString> caminho; // dela ate o primeiro nivel
    std::set<wxString> vistas;
    for (wxString acima = id; !acima.empty() && vistas.insert(acima).second;) {
        caminho.push_back(acima);
        const DataSet dados = database->Execute("SELECT id_pai FROM plano_contas WHERE id = " + database->Escapar(acima));
        acima = dados.linhas.empty() ? wxString() : dados.linhas[0][0];
    }
    wxTreeItemId item = m_arvore->GetRootItem();
    wxTreeItemIdValue cookie;
    wxTreeItemId escolhida = m_arvore->GetFirstChild(item, cookie);
    for (auto atual = caminho.rbegin(); atual != caminho.rend(); ++atual) {
        LerAbaixo(item);
        wxTreeItemId abaixo = m_arvore->GetFirstChild(item, cookie);
        while (abaixo.IsOk() && ids[abaixo.GetID()] != *atual) {
            abaixo = m_arvore->GetNextChild(item, cookie);
        }
        if (!abaixo.IsOk()) {
            break;
        }
        item = escolhida = abaixo;
    }
    m_arvore->SelectItem(escolhida);
    m_arvore->EnsureVisible(escolhida); // abre as de cima
}
