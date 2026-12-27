#include "FrameConexao.h"
#include "ClassDatabaseFactory.h"
#include "Util.h"
#include <wx/filedlg.h>

FrameConexao::FrameConexao(wxWindow* parent, ClassConfig& config, const ConfigBanco& banco)
    : FrameBasico(parent, wxID_ANY, banco.id ? L"Alterar conexão" : L"Nova conexão"), config(config), banco(banco)
{
    wxFlexGridSizer* linhaTipo = new wxFlexGridSizer(2, 6, 8);
    linhaTipo->AddGrowableCol(1);
    m_txtNome = new wxTextCtrl(this, wxID_ANY, banco.nome);
    linhaTipo->Add(new wxStaticText(this, wxID_ANY, L"Nome da conexão:"), 0, wxALIGN_CENTER_VERTICAL);
    linhaTipo->Add(m_txtNome, 1, wxEXPAND);
    m_tipo = new wxChoice(this, wxID_ANY);
    m_tipo->Append("SQLite");
    m_tipo->Append("MySQL");
    m_tipo->SetSelection(banco.tipo == TipoBanco::MySQL ? 1 : 0);
    linhaTipo->Add(new wxStaticText(this, wxID_ANY, "Banco de dados:"), 0, wxALIGN_CENTER_VERTICAL);
    linhaTipo->Add(m_tipo, 1, wxEXPAND);

    m_painelSQLite = CriarPainelSQLite();
    m_painelMySQL = CriarPainelMySQL();

    wxButton* testar = new wxButton(this, wxID_ANY, L"&Testar conexão");
    wxButton* salvar = new wxButton(this, wxID_OK, "&Salvar");
    wxButton* cancelar = new wxButton(this, wxID_CANCEL, "&Cancelar");
    salvar->SetDefault();
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(testar);
    botoes->AddStretchSpacer();
    botoes->Add(salvar, 0, wxLEFT, 8);
    botoes->Add(cancelar, 0, wxLEFT, 8);

    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(linhaTipo, 0, wxEXPAND | wxALL, 10);
    principal->Add(m_painelSQLite, 0, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(m_painelMySQL, 0, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->AddStretchSpacer();
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);
    principal->SetMinSize(wxSize(460, -1));
    SetSizer(principal);

    m_tipo->Bind(wxEVT_CHOICE, &FrameConexao::OnTipo, this);
    testar->Bind(wxEVT_BUTTON, &FrameConexao::OnTestar, this);
    salvar->Bind(wxEVT_BUTTON, &FrameConexao::OnSalvar, this);

    MostrarPainel();
    Centre();
}

wxPanel* FrameConexao::CriarPainelSQLite(void)
{
    wxPanel* painel = new wxPanel(this);
    m_txtArquivo = new wxTextCtrl(painel, wxID_ANY, banco.sqlite_arquivo);
    wxButton* procurar = new wxButton(painel, wxID_ANY, "&Procurar...");
    procurar->Bind(wxEVT_BUTTON, &FrameConexao::OnProcurar, this);

    wxFlexGridSizer* campos = new wxFlexGridSizer(3, 6, 8);
    campos->AddGrowableCol(1);
    campos->Add(new wxStaticText(painel, wxID_ANY, "Arquivo:"), 0, wxALIGN_CENTER_VERTICAL);
    campos->Add(m_txtArquivo, 1, wxEXPAND);
    campos->Add(procurar);

    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(campos, 0, wxEXPAND);
    sizer->Add(new wxStaticText(painel, wxID_ANY,
        L"Se o arquivo não existir, ele será criado. Sem pasta, fica junto do programa."), 0, wxTOP, 6);
    painel->SetSizer(sizer);
    return painel;
}

wxPanel* FrameConexao::CriarPainelMySQL(void)
{
    wxPanel* painel = new wxPanel(this);
    m_txtHost = new wxTextCtrl(painel, wxID_ANY, banco.mysql_host);
    m_spinPorta = new wxSpinCtrl(painel, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize,
        wxSP_ARROW_KEYS, 1, 65535, banco.mysql_porta);
    m_txtUsuario = new wxTextCtrl(painel, wxID_ANY, banco.mysql_usuario);
    m_txtSenha = new wxTextCtrl(painel, wxID_ANY, banco.mysql_senha,
        wxDefaultPosition, wxDefaultSize, wxTE_PASSWORD);
    m_txtBanco = new wxTextCtrl(painel, wxID_ANY, banco.mysql_banco);
    m_chkSSL = new wxCheckBox(painel, wxID_ANY, L"Exigir conexão segura (SSL) com certificado válido");
    m_chkSSL->SetValue(banco.mysql_ssl);

    wxFlexGridSizer* campos = new wxFlexGridSizer(2, 6, 8);
    campos->AddGrowableCol(1);
    const auto adicionar = [&](const wxString& rotulo, wxWindow* campo, int flags) {
        campos->Add(new wxStaticText(painel, wxID_ANY, rotulo), 0, wxALIGN_CENTER_VERTICAL);
        campos->Add(campo, 1, flags);
    };
    adicionar("Servidor:", m_txtHost, wxEXPAND);
    adicionar("Porta:", m_spinPorta, 0);
    adicionar(L"Usuário:", m_txtUsuario, wxEXPAND);
    adicionar("Senha:", m_txtSenha, wxEXPAND);
    adicionar("Nome do banco:", m_txtBanco, wxEXPAND);
    adicionar(wxEmptyString, m_chkSSL, 0);
    painel->SetSizer(campos);
    return painel;
}

void FrameConexao::MostrarPainel(void)
{
    const bool mysql = m_tipo->GetSelection() == 1;
    m_painelSQLite->Show(!mysql);
    m_painelMySQL->Show(mysql);
    GetSizer()->SetSizeHints(this);
}

bool FrameConexao::LerCampos(ConfigBanco& banco)
{
    banco.nome = m_txtNome->GetValue().Trim().Trim(false);
    banco.tipo = m_tipo->GetSelection() == 1 ? TipoBanco::MySQL : TipoBanco::SQLite;
    banco.sqlite_arquivo = m_txtArquivo->GetValue().Trim().Trim(false);
    banco.mysql_host = m_txtHost->GetValue().Trim().Trim(false);
    banco.mysql_porta = m_spinPorta->GetValue();
    banco.mysql_usuario = m_txtUsuario->GetValue().Trim().Trim(false);
    banco.mysql_senha = m_txtSenha->GetValue();
    banco.mysql_banco = m_txtBanco->GetValue().Trim().Trim(false);
    banco.mysql_ssl = m_chkSSL->GetValue();

    wxString faltando;
    if (banco.nome.empty()) faltando = L"o nome da conexão";
    else if (banco.tipo == TipoBanco::SQLite) {
        if (banco.sqlite_arquivo.empty()) faltando = "o arquivo do banco";
    }
    else if (banco.mysql_host.empty()) faltando = "o servidor";
    else if (banco.mysql_usuario.empty()) faltando = L"o usuário";
    else if (banco.mysql_banco.empty()) faltando = "o nome do banco";

    if (!faltando.empty()) {
        wxMessageBox("Informe " + faltando + ".", L"Atenção", wxOK | wxICON_WARNING, this);
        return false;
    }
    return true;
}

// Lanca DatabaseException se nao conectar.
void FrameConexao::TestarConexao(const ConfigBanco& banco)
{
    wxBusyCursor ampulheta;
    ClassDatabaseFactory::Criar(banco)->Conectar();
}

void FrameConexao::OnTipo(wxCommandEvent& event)
{
    MostrarPainel();
}

void FrameConexao::OnProcurar(wxCommandEvent& event)
{
    // wxFD_SAVE permite tanto escolher um arquivo existente quanto criar um novo.
    wxFileDialog dialogo(this, "Arquivo do banco SQLite", PastaPrograma(), "erp.db",
        "Banco SQLite (*.db)|*.db|Todos os arquivos (*.*)|*.*", wxFD_SAVE);
    if (dialogo.ShowModal() == wxID_OK) {
        m_txtArquivo->SetValue(dialogo.GetPath());
    }
}

void FrameConexao::OnTestar(wxCommandEvent& event)
{
    ConfigBanco novo = banco;
    if (!LerCampos(novo)) {
        return;
    }
    try {
        TestarConexao(novo);
        wxMessageBox(L"Conexão realizada com sucesso.", L"Configuração", wxOK | wxICON_INFORMATION, this);
    }
    catch (const DatabaseException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FrameConexao::OnSalvar(wxCommandEvent& event)
{
    ConfigBanco novo = banco;
    if (!LerCampos(novo)) {
        return;
    }
    try {
        TestarConexao(novo);
    }
    catch (const DatabaseException& e) {
        if (wxMessageBox(e.Mensagem() + L"\n\nDeseja salvar a conexão mesmo assim?", L"Confirmação",
                wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
            return;
        }
    }

    try {
        config.Salvar(novo);
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        return;
    }
    banco = novo;
    EndModal(wxID_OK);
}
