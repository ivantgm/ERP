#include "FrameConfigBanco.h"
#include "ClassDatabaseFactory.h"
#include "FrameConexao.h"

FrameConfigBanco::FrameConfigBanco(wxWindow* parent, ClassConfig& config)
    : FrameBasico(parent, wxID_ANY, L"Configuração do banco de dados", wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER), config(config)
{
    m_lista = new wxListView(this, wxID_ANY, wxDefaultPosition, wxSize(620, 220),
        wxLC_REPORT | wxLC_SINGLE_SEL | wxLC_HRULES | wxLC_VRULES);
    m_lista->AppendColumn(L"Padrão", wxLIST_FORMAT_CENTER, 60);
    m_lista->AppendColumn("Nome", wxLIST_FORMAT_LEFT, 160);
    m_lista->AppendColumn(L"Conexão", wxLIST_FORMAT_LEFT, 380);

    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    const auto criarBotao = [&](const wxString& rotulo) {
        wxButton* botao = new wxButton(this, wxID_ANY, rotulo);
        botoes->Add(botao, 0, wxRIGHT, 8);
        return botao;
    };
    wxButton* nova = criarBotao("&Nova");
    m_btnAlterar = criarBotao("&Alterar");
    m_btnExcluir = criarBotao("&Excluir");
    m_btnPadrao = criarBotao(L"&Definir como padrão");
    botoes->AddStretchSpacer();
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(m_lista, 1, wxEXPAND | wxALL, 10);
    principal->Add(botoes, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    principal->Add(new wxStaticText(this, wxID_ANY, L"Dica: a conexão padrão já vem escolhida na tela de login. As alterações valem a partir do próximo login."),
        0, wxLEFT | wxRIGHT | wxBOTTOM, 10);
    SetSizerAndFit(principal);

    nova->Bind(wxEVT_BUTTON, &FrameConfigBanco::OnNova, this);
    m_btnAlterar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Alterar(); });
    m_btnExcluir->Bind(wxEVT_BUTTON, &FrameConfigBanco::OnExcluir, this);
    m_btnPadrao->Bind(wxEVT_BUTTON, &FrameConfigBanco::OnPadrao, this);
    m_lista->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent&) { Alterar(); });
    m_lista->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent&) { AtualizarBotoes(); });
    m_lista->Bind(wxEVT_LIST_ITEM_DESELECTED, [this](wxListEvent&) { AtualizarBotoes(); });

    Carregar(0);
    CentreOnParent();
}

void FrameConfigBanco::Carregar(long long id_selecionado)
{
    try {
        conexoes = config.Listar();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        return;
    }

    m_lista->DeleteAllItems();
    for (long i = 0; i < static_cast<long>(conexoes.size()); i++) {
        const ConfigBanco& banco = conexoes[i];
        m_lista->InsertItem(i, banco.padrao ? "Sim" : "");
        m_lista->SetItem(i, 1, banco.nome);
        m_lista->SetItem(i, 2, ClassDatabaseFactory::Criar(banco)->Descricao());
        if (banco.id == id_selecionado || (id_selecionado == 0 && banco.padrao)) {
            m_lista->Select(i);
            m_lista->Focus(i);
        }
    }
    AtualizarBotoes();
}

const ConfigBanco* FrameConfigBanco::Selecionada(void) const
{
    const long i = m_lista->GetFirstSelected();
    return i >= 0 && i < static_cast<long>(conexoes.size()) ? &conexoes[i] : nullptr;
}

void FrameConfigBanco::AtualizarBotoes(void)
{
    const ConfigBanco* banco = Selecionada();
    m_btnAlterar->Enable(banco != nullptr);
    m_btnExcluir->Enable(banco != nullptr);
    m_btnPadrao->Enable(banco != nullptr);
    m_btnPadrao->SetLabel(banco && banco->padrao ? L"&Remover padrão" : L"&Definir como padrão");
    Layout(); // os dois textos tem larguras diferentes
}

void FrameConfigBanco::Editar(const ConfigBanco& banco)
{
    FrameConexao dialogo(this, config, banco);
    if (dialogo.ShowModal() == wxID_OK) {
        Carregar(dialogo.Banco().id);
    }
}

void FrameConfigBanco::Alterar(void)
{
    if (const ConfigBanco* banco = Selecionada()) {
        Editar(*banco);
    }
}

void FrameConfigBanco::OnNova(wxCommandEvent& event)
{
    Editar(ConfigBanco());
}

void FrameConfigBanco::OnExcluir(wxCommandEvent& event)
{
    const ConfigBanco* banco = Selecionada();
    if (!banco || wxMessageBox(wxString::Format(
            L"Deseja excluir a conexão \"%s\"?\n\nO banco de dados não será apagado.", banco->nome),
            L"Confirmação", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    try {
        config.Excluir(banco->id);
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
    Carregar(0);
}

void FrameConfigBanco::OnPadrao(wxCommandEvent& event)
{
    const ConfigBanco* banco = Selecionada();
    if (!banco) {
        return;
    }
    const long long id = banco->id;
    try {
        config.DefinirPadrao(banco->padrao ? 0 : id);
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
    Carregar(id);
}
