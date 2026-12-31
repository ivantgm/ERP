#include "PanelMenu.h"

using Json = PanelMenu::Json;

PanelMenu::PanelMenu(wxWindow* parent, Uso uso) : wxPanel(parent), uso(uso)
{
    m_lblObservacao = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblObservacao->Hide();
    m_arvore = new wxTreeCtrl(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(300, 200)),
        wxTR_HAS_BUTTONS | wxTR_LINES_AT_ROOT | wxTR_HIDE_ROOT | wxTR_SINGLE);

    wxStaticBoxSizer* grupo = new wxStaticBoxSizer(wxVERTICAL, this, L"Opções do item");
    wxWindow* caixa = grupo->GetStaticBox();
    m_lblItem = new wxStaticText(caixa, wxID_ANY, wxEmptyString);
    m_lblItem->SetFont(m_lblItem->GetFont().Bold());
    m_habilitado = new wxCheckBox(caixa, wxID_ANY, "Habilitado");
    m_modificavel = new wxCheckBox(caixa, wxID_ANY, L"Modificável no usuário");
    m_modificavel->SetToolTip(L"Desmarcado, o usuário herda esta permissão e ela não pode ser trocada no cadastro dele.");
    m_lblAviso = new wxStaticText(caixa, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE);
    grupo->Add(m_lblItem, 0, wxEXPAND | wxALL, 6);
    grupo->Add(m_habilitado, 0, wxALL, 6);
    grupo->Add(m_modificavel, 0, wxALL, 6);
    grupo->Add(m_lblAviso, 1, wxEXPAND | wxALL, 6);

    wxBoxSizer* lados = new wxBoxSizer(wxHORIZONTAL);
    lados->Add(m_arvore, 1, wxEXPAND | wxRIGHT, 8);
    lados->Add(grupo, 1, wxEXPAND);
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_lblObservacao, 0, wxEXPAND | wxBOTTOM, 6);
    principal->Add(lados, 1, wxEXPAND);
    SetSizer(principal);

    m_arvore->Bind(wxEVT_TREE_SEL_CHANGED, [this](wxTreeEvent&) { MostrarOpcoes(); });
    m_arvore->Bind(wxEVT_CONTEXT_MENU, &PanelMenu::OnMenuArvore, this);
    m_habilitado->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent& event) { OnOpcao("habilitado", event.IsChecked()); });
    m_modificavel->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent& event) { OnOpcao("modificavel", event.IsChecked()); });
    MostrarOpcoes();
}

PanelMenu::~PanelMenu(void)
{
    // A arvore so e apagada depois deste painel, e ainda avisa que a selecao mudou.
    m_arvore->SetEvtHandlerEnabled(false);
}

void PanelMenu::SetMenu(const Json& menu)
{
    const Json* selecionado = Selecionado();
    const std::string chave = selecionado ? selecionado->value("chave", "") : "";

    // Primeiro os nos: apagar a arvore avisa que a selecao mudou.
    nos.clear();
    m_arvore->DeleteAllItems();
    this->menu = menu;
    const wxTreeItemId raiz = m_arvore->AddRoot("Menu");
    Incluir(raiz, this->menu["itens"]);
    AtualizarArvore(raiz, true);
    m_arvore->ExpandAll();

    for (const auto& no : nos) {
        if (no.second->value("chave", "") == chave) {
            m_arvore->SelectItem(wxTreeItemId(no.first));
        }
    }
    if (!m_arvore->GetSelection().IsOk()) {
        wxTreeItemIdValue cookie;
        m_arvore->SelectItem(m_arvore->GetFirstChild(raiz, cookie));
    }
    m_arvore->EnsureVisible(m_arvore->GetSelection());
    MostrarOpcoes();
}

void PanelMenu::Incluir(const wxTreeItemId& pai, Json& itens)
{
    for (Json& item : itens) {
        const wxTreeItemId id = m_arvore->AppendItem(pai, wxEmptyString);
        nos[id.GetID()] = &item;
        if (item.contains("itens")) {
            Incluir(id, item["itens"]);
        }
    }
}

void PanelMenu::AtualizarArvore(const wxTreeItemId& pai, bool pai_habilitado)
{
    wxTreeItemIdValue cookie;
    for (wxTreeItemId id = m_arvore->GetFirstChild(pai, cookie); id.IsOk(); id = m_arvore->GetNextChild(pai, cookie)) {
        const Json& item = *nos[id.GetID()];
        const bool habilitado = item.value("habilitado", false);
        const bool modificavel = item.value("modificavel", false);
        wxString texto = wxString::FromUTF8(item.value("texto", ""));
        if (!habilitado || !modificavel) {
            texto += habilitado ? L" (não modificável)" : modificavel ? L" (desabilitado)" : L" (desabilitado, não modificável)";
        }
        if (item.value("ajustado", false)) {
            texto += L" (ajustado no usuário)";
        }
        const bool liberado = pai_habilitado && habilitado;
        m_arvore->SetItemText(id, texto);
        m_arvore->SetItemTextColour(id, wxSystemSettings::GetColour(liberado ? wxSYS_COLOUR_WINDOWTEXT : wxSYS_COLOUR_GRAYTEXT));
        AtualizarArvore(id, liberado);
    }
}

Json* PanelMenu::Selecionado(void) const
{
    const auto no = nos.find(m_arvore->GetSelection().GetID());
    return no != nos.end() ? no->second : nullptr;
}

void PanelMenu::MostrarOpcoes(void)
{
    const Json* item = Selecionado();
    m_lblItem->SetLabelText(item ? wxString::FromUTF8(item->value("texto", "")) : wxString());
    m_habilitado->SetValue(item && item->value("habilitado", false));
    m_modificavel->SetValue(item && item->value("modificavel", false));
    const bool do_usuario = uso == Uso::Usuario;
    const bool preso = do_usuario && item && !item->value("modificavel", false);
    m_habilitado->Enable(item && edicao && !preso);
    m_modificavel->Enable(item && edicao && !do_usuario);

    wxString aviso;
    if (preso) {
        aviso = L"O usuário só pode trocar o que o grupo deixa como modificável.";
    }
    else if (item && item->value("ajustado", false)) {
        aviso = item->value("do_grupo", false) ? L"Ajustado neste usuário: no grupo, está habilitado." :
            L"Ajustado neste usuário: no grupo, está desabilitado.";
    }
    else if (item && item->contains("itens")) {
        aviso = L"Desabilitar este menu desabilita também todos os itens dele.";
    }
    else if (item) {
        const auto pai = nos.find(m_arvore->GetItemParent(m_arvore->GetSelection()).GetID());
        if (pai != nos.end() && !pai->second->value("habilitado", false)) {
            aviso = wxString::Format(L"O menu \"%s\" está desabilitado, então este item também fica.",
                wxString::FromUTF8(pai->second->value("texto", "")));
        }
    }
    m_lblAviso->SetLabelText(aviso);
    m_lblAviso->Wrap(m_lblAviso->GetClientSize().x);
}

void PanelMenu::PermitirEdicao(bool permitir)
{
    edicao = permitir;
    MostrarOpcoes();
}

void PanelMenu::SetObservacao(const wxString& texto)
{
    m_lblObservacao->SetLabelText(texto);
    m_lblObservacao->Show(!texto.empty());
    Layout();
}

void PanelMenu::OnOpcao(const char* atributo, bool valor)
{
    if (Json* item = Selecionado()) {
        if (atributo == std::string("habilitado")) {
            Habilitar(*item, valor);
        }
        else {
            (*item)[atributo] = valor;
        }
        AtualizarArvore(m_arvore->GetRootItem(), true);
        MostrarOpcoes();
    }
}

void PanelMenu::Habilitar(Json& item, bool valor)
{
    item["habilitado"] = valor; // o atributo ja existe, entao os outros nos nao mudam de endereco
    if (uso == Uso::Usuario) {
        item["ajustado"] = valor != item.value("do_grupo", false); // igual ao grupo, volta a segui-lo
    }
}

void PanelMenu::DesabilitarTudo(Json& itens)
{
    for (Json& item : itens) {
        if (PodeHabilitar(item)) {
            Habilitar(item, false);
        }
        if (item.contains("itens")) {
            DesabilitarTudo(item["itens"]);
        }
    }
}

bool PanelMenu::Inverter(Json& itens, bool pai_habilitado)
{
    bool sobrou = false;
    for (Json& item : itens) {
        const bool liberado = pai_habilitado && item.value("habilitado", false);
        if (!item.contains("itens")) {
            if (PodeHabilitar(item)) {
                Habilitar(item, !liberado);
            }
        }
        else if (PodeHabilitar(item)) {
            Habilitar(item, Inverter(item["itens"], liberado));
        }
        else if (liberado) { // preso e desabilitado, os itens dele nao seriam liberados
            Inverter(item["itens"], true);
        }
        sobrou = sobrou || item.value("habilitado", false);
    }
    return sobrou;
}

void PanelMenu::OnMenuArvore(wxContextMenuEvent& event)
{
    enum { ID_Desabilitar = 1, ID_Inverter };
    wxMenu opcoes;
    opcoes.Append(ID_Desabilitar, "&Desabilitar Tudo");
    opcoes.Append(ID_Inverter, "&Inverter");
    opcoes.Enable(ID_Desabilitar, edicao);
    opcoes.Enable(ID_Inverter, edicao);
    // Pelo teclado, nao ha posicao do mouse: abre no item selecionado.
    wxPoint onde = event.GetPosition();
    if (onde == wxDefaultPosition) {
        wxRect item;
        const wxTreeItemId selecionado = m_arvore->GetSelection();
        onde = selecionado.IsOk() && m_arvore->GetBoundingRect(selecionado, item, true) ? item.GetBottomLeft() : wxPoint(0, 0);
    }
    else {
        onde = m_arvore->ScreenToClient(onde);
    }
    switch (m_arvore->GetPopupMenuSelectionFromUser(opcoes, onde)) {
    case ID_Desabilitar:
        DesabilitarTudo(menu["itens"]);
        break;
    case ID_Inverter:
        Inverter(menu["itens"], true);
        break;
    default:
        return;
    }
    AtualizarArvore(m_arvore->GetRootItem(), true);
    MostrarOpcoes();
}
