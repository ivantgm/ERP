#include "FrameLogin.h"
#include "ClassAtualizacao.h"
#include "ClassDatabaseFactory.h"
#include "FrameConfigBanco.h"

FrameLogin::FrameLogin(wxWindow* parent, ClassConfig& config)
    : FrameBasico(parent, wxID_ANY, "ERP - Login"), config(config)
{
    m_conexao = new wxChoice(this, wxID_ANY);
    m_txtLogin = new wxTextCtrl(this, wxID_ANY);
    m_txtSenha = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTE_PASSWORD);

    wxFlexGridSizer* campos = new wxFlexGridSizer(2, 6, 8);
    campos->AddGrowableCol(1);
    const auto adicionar = [&](const wxString& rotulo, wxWindow* campo) {
        campos->Add(new wxStaticText(this, wxID_ANY, rotulo), 0, wxALIGN_CENTER_VERTICAL);
        campos->Add(campo, 1, wxEXPAND);
    };
    adicionar(L"Conexão:", m_conexao);
    adicionar(L"Usuário:", m_txtLogin);
    adicionar("Senha:", m_txtSenha);
    m_salvarSenha = new wxCheckBox(this, wxID_ANY, "Salvar senha");
    m_salvarSenha->SetToolTip(L"Guarda o usuário e a senha desta conexão, criptografados, neste computador.");
    campos->AddSpacer(0);
    campos->Add(m_salvarSenha);

    wxButton* btnConexoes = new wxButton(this, wxID_ANY, L"C&onexões...");
    wxButton* entrar = new wxButton(this, wxID_OK, "&Entrar");
    entrar->SetDefault();
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(btnConexoes);
    botoes->AddStretchSpacer();
    botoes->Add(entrar, 0, wxLEFT, 8);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"), 0, wxLEFT, 8);

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(campos, 0, wxEXPAND | wxALL, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    principal->SetMinSize(wxSize(420, -1));
    SetSizerAndFit(principal);

    btnConexoes->Bind(wxEVT_BUTTON, &FrameLogin::OnConexoes, this);
    entrar->Bind(wxEVT_BUTTON, &FrameLogin::OnEntrar, this);
    m_conexao->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { PreencherLogin(); });
    m_salvarSenha->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { TravarLogin(); });

    CarregarConexoes();
    if (m_conexao->GetSelection() == wxNOT_FOUND) {
        m_conexao->SetFocus();
    }
    else if (m_txtLogin->IsEmpty()) {
        m_txtLogin->SetFocus();
    }
    else if (m_txtSenha->IsEmpty()) {
        m_txtSenha->SetFocus();
    }
    else {
        entrar->SetFocus();
    }
    CentreOnParent();
}

void FrameLogin::CarregarConexoes(void)
{
    try {
        conexoes = config.Listar();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        return;
    }

    // Escolhe a padrao ou, se so existir uma, ela mesma. Senao, o usuario escolhe.
    m_conexao->Clear();
    for (const auto& banco : conexoes) {
        const int i = m_conexao->Append(banco.nome);
        if (banco.padrao || conexoes.size() == 1) {
            m_conexao->SetSelection(i);
        }
    }
    PreencherLogin();
}

void FrameLogin::PreencherLogin(void)
{
    LoginSalvo login;
    const int i = m_conexao->GetSelection();
    if (i != wxNOT_FOUND) {
        try {
            login = config.LerLogin(conexoes[i].id);
        }
        catch (const ERPException& e) {
            wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        }
    }

    // Sem login salvo, mantem o que foi digitado, mas nao o de outra conexao.
    const bool salvo = !login.usuario.empty();
    if (salvo || login_preenchido) {
        m_txtLogin->ChangeValue(login.usuario);
        m_txtSenha->ChangeValue(login.senha);
        m_salvarSenha->SetValue(salvo);
    }
    login_preenchido = salvo;
    TravarLogin();
}

void FrameLogin::TravarLogin(void)
{
    const bool travar = m_salvarSenha->GetValue() && !m_txtLogin->IsEmpty() && !m_txtSenha->IsEmpty();
    m_txtLogin->Enable(!travar);
    m_txtSenha->Enable(!travar);
}

void FrameLogin::GuardarLogin(long long conexao, const wxString& usuario)
{
    try {
        if (m_salvarSenha->GetValue()) {
            config.SalvarLogin(conexao, { usuario, m_txtSenha->GetValue() });
        }
        else {
            config.EsquecerLogin(conexao);
        }
    }
    catch (const ERPException& e) {
        // O login ja foi aceito: avisa e deixa entrar.
        wxMessageBox(L"Não foi possível atualizar a senha salva.\n\n" + e.Mensagem(),
            L"Atenção", wxOK | wxICON_WARNING, this);
    }
}

void FrameLogin::OnConexoes(wxCommandEvent& event)
{
    FrameConfigBanco dialogo(this, config);
    dialogo.ShowModal();
    CarregarConexoes();
}

bool FrameLogin::AtualizarBanco(ClassDatabase& database, bool pode_perguntar)
{
    ClassAtualizacao atualizacao(database, AtualizacoesERP());
    const std::vector<Atualizacao> pendentes = atualizacao.Pendentes();
    if (pendentes.empty()) {
        return true;
    }

    // SQLite: automatico, com copia antes. MySQL: outros computadores podem
    // estar usando o banco e a copia e feita fora do ERP, entao pergunta.
    const bool vazio = database.GetEstrutura().empty();
    const bool outro_programa = atualizacao.BancoDeOutroPrograma();
    const bool mysql = database.Tipo() == TipoBanco::MySQL;
    if (mysql || outro_programa) {
        if (!pode_perguntar) {
            return false;
        }
        wxString texto;
        if (outro_programa) {
            texto = L"Este banco já tem tabelas, mas não foi criado pelo ERP. Confira se é o banco certo.\n\n";
        }
        texto += L"Serão aplicadas estas atualizações na estrutura do banco:\n";
        for (const auto& item : pendentes) {
            texto += wxString::Format("\n%d - %s", item.numero, item.descricao);
        }
        if (mysql && !vazio) {
            texto += L"\n\nFaça um backup do banco e feche o ERP nos outros computadores antes de continuar.";
        }
        if (wxMessageBox(texto + L"\n\nDeseja atualizar agora?", L"Atualização do banco",
                wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
            return false;
        }
    }

    wxBusyCursor ampulheta;
    if (!vazio) {
        database.FazerCopia();
    }
    atualizacao.Aplicar();
    return true;
}

bool FrameLogin::Autenticar(const ConfigBanco& banco, bool sozinho)
{
    if (banco.tipo == TipoBanco::MySQL && banco.senha_ilegivel) {
        throw ConfigException(L"A senha desta conexão foi gravada por outro usuário do Windows.\n"
            L"Informe a senha novamente em Conexões > Alterar.");
    }

    Sessao nova;
    nova.conexao = banco.nome;
    nova.database = ClassDatabaseFactory::Criar(banco);
    ClassUsuario usuarios(*nova.database);
    {
        wxBusyCursor ampulheta;
        nova.database->Conectar();
    }
    if (!AtualizarBanco(*nova.database, !sozinho)) {
        return false;
    }

    wxBusyCursor ampulheta;
    if (sozinho && !usuarios.SoTemAdministrador()) {
        return false;
    }
    nova.usuario = usuarios.Autenticar(m_txtLogin->GetValue(), m_txtSenha->GetValue());
    nova.database->SetUsuario(nova.usuario.id);
    sessao = nova;
    return true;
}

bool FrameLogin::EntrarSozinho(void)
{
    const int i = m_conexao->GetSelection();
    if (i == wxNOT_FOUND || !login_preenchido || m_txtSenha->IsEmpty()) {
        return false;
    }
    try {
        return Autenticar(conexoes[i], true);
    }
    catch (const UsuarioException&) {
        // A senha mudou depois de salva: libera os campos para digitar a nova.
        m_txtSenha->Clear();
        TravarLogin();
        m_txtSenha->SetFocus();
    }
    catch (const ERPException&) {
    }
    return false;
}

void FrameLogin::OnEntrar(wxCommandEvent& event)
{
    const int i = m_conexao->GetSelection();
    if (i == wxNOT_FOUND) {
        wxMessageBox(L"Escolha uma conexão.", L"Atenção", wxOK | wxICON_WARNING, this);
        return;
    }
    const ConfigBanco& banco = conexoes[i];

    try {
        if (!Autenticar(banco, false)) {
            return;
        }
    }
    catch (const UsuarioException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        m_txtSenha->Clear();
        TravarLogin(); // sem a senha, libera os campos
        m_txtSenha->SetFocus();
        return;
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        return;
    }
    GuardarLogin(banco.id, sessao.usuario.login);
    EndModal(wxID_OK);
}
