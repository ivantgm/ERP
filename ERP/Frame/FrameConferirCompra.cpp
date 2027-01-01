#include "FrameConferirCompra.h"
#include "CadastrosLookup.h"
#include "ClassRegistro.h"
#include "FrameDiferencasCompra.h"
#include "Util.h"
#include "Vigencia.h"

static wxString Mostrar(const Decimal& quantidade)
{
    return FormatarNumero(quantidade.Texto(0), 0);
}

FrameConferirCompra::FrameConferirCompra(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& id)
    : FrameBasico(parent, wxID_ANY, "Conferir a compra " + id, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX),
    database(database), conferencia(*database), id(id)
{
    const DataSet dados = database->Execute("SELECT c.numero, p.nome, c.situacao FROM compra c JOIN pessoa p ON p.id = c.id_fornecedor WHERE c.id = " + database->Escapar(id));
    if (dados.linhas.empty() || dados.linhas[0][2] != "C") {
        throw ERPException(L"Esta compra não está mais em conferência.");
    }
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    wxStaticText* titulo = new wxStaticText(this, wxID_ANY, wxEmptyString);
    titulo->SetLabelText((dados.linhas[0][0].empty() ? wxString("Compra sem nota") : "Nota " + dados.linhas[0][0]) + ", de " + dados.linhas[0][1]);
    titulo->SetFont(titulo->GetFont().Bold());
    principal->Add(titulo, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);

    wxString recontar;
    for (const wxString& nome : conferencia.Recontar(id)) {
        recontar += (recontar.empty() ? "" : ", ") + nome;
    }
    if (!recontar.empty()) {
        wxStaticText* aviso = new wxStaticText(this, wxID_ANY, wxEmptyString);
        aviso->SetLabelText("Conte de novo: " + recontar + L". O resto da contagem continua valendo.");
        aviso->Wrap(FromDIP(840));
        principal->Add(aviso, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
    }

    m_txtCodigo = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(220, -1)));
    m_txtCodigo->SetMaxLength(60);
    wxButton* procurar = new wxButton(this, wxID_ANY, "&Procurar...");
    m_lblProduto = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END | wxST_NO_AUTORESIZE);
    m_lblProduto->SetFont(m_lblProduto->GetFont().Bold());
    wxBoxSizer* linha = new wxBoxSizer(wxHORIZONTAL);
    const auto campo = [&](const wxString& rotulo, wxWindow* controle) {
        linha->Add(new wxStaticText(this, wxID_ANY, rotulo), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
        linha->Add(controle, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 14);
    };
    campo(L"Código de barras, SKU ou código:", m_txtCodigo);
    linha->Add(procurar, 0, wxALIGN_CENTER_VERTICAL);
    principal->Add(linha, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(m_lblProduto, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);

    m_txtQuantidade = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(90, -1)), wxTE_RIGHT);
    m_lblTotal = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_txtLote = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(160, -1)));
    m_txtLote->SetMaxLength(20);
    m_txtValidade = new DateTextCtrl(this);
    wxButton* gravar = new wxButton(this, wxID_ANY, "&Gravar leitura");
    linha = new wxBoxSizer(wxHORIZONTAL);
    campo("Quantidade:", m_txtQuantidade);
    linha->Add(m_lblTotal, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 14);
    campo("Lote:", m_txtLote);
    campo("Validade:", m_txtValidade);
    linha->Add(gravar, 0, wxALIGN_CENTER_VERTICAL);
    principal->Add(linha, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);

    m_grid = new Grid(this);
    m_grid->SetMinSize(FromDIP(wxSize(860, 280)));
    m_grid->SetNomeArquivo(GetTitle());
    m_grid->SetRegistro(ClassRegistro::CaminhoUsuario(*database) + "\\Colunas\\" + NomeClasse());
    m_grid->AdicionarBotao("&Excluir leitura", wxART_DELETE, [this] { Excluir(); }, Grid::Painel::EmCima);
    principal->Add(m_grid->Janela(), 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);

    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    wxButton* concluir = new wxButton(this, wxID_ANY, "C&oncluir...");
    botoes->Add(new wxStaticText(this, wxID_ANY, L"Cada leitura já fica gravada. Dá para fechar e continuar depois."), 1, wxALIGN_CENTER_VERTICAL);
    botoes->Add(concluir, 0, wxRIGHT, 8);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Fechar"));
    principal->Add(botoes, 0, wxEXPAND | wxALL, 12);
    SetSizer(principal);
    Atualizar();
    Limpar();
    Fit();
    CentreOnParent();

    for (wxWindow* controle : std::vector<wxWindow*>{ m_txtCodigo, m_txtQuantidade, m_txtLote, m_txtValidade }) {
        controle->Bind(wxEVT_CHAR_HOOK, [this, controle](wxKeyEvent& event) { // antes do botao padrao da janela
            if (event.GetKeyCode() != WXK_RETURN && event.GetKeyCode() != WXK_NUMPAD_ENTER) {
                event.Skip();
            }
            else if (!event.IsAutoRepeat()) {
                Tentar([&] { Avancar(controle); });
            }
        });
    }
    m_txtCodigo->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        if (lido && m_txtCodigo->GetValue().Strip(wxString::both) != codigo_lido) { // o da tela era de outro
            lido.reset();
            MostrarProduto();
        }
    });
    m_txtQuantidade->Bind(wxEVT_TEXT, [this](wxCommandEvent&) { MostrarTotal(); });
    procurar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Tentar([this] { Procurar(); }); });
    gravar->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Tentar([this] { Gravar(); }); });
    concluir->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Tentar([this] { Concluir(); }); });
}

void FrameConferirCompra::Tentar(const std::function<void(void)>& acao)
{
    try {
        acao();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

// O foco volta para o campo com a falha, com o texto marcado, para o leitor escrever por cima.
static ERPException Falha(wxTextCtrl* campo, const wxString& mensagem)
{
    campo->SetFocus();
    campo->SelectAll();
    return ERPException(mensagem);
}

void FrameConferirCompra::Avancar(wxWindow* campo)
{
    if (campo == m_txtCodigo) {
        LerCodigo();
        m_txtQuantidade->SetFocus();
        m_txtQuantidade->SelectAll();
    }
    else if (campo == m_txtQuantidade && lido && lido->controle != "N") {
        m_txtLote->SetFocus();
    }
    else if (campo == m_txtLote) {
        m_txtValidade->SetFocus();
    }
    else {
        Gravar();
    }
}

void FrameConferirCompra::LerCodigo(void)
{
    const wxString codigo = m_txtCodigo->GetValue().Strip(wxString::both);
    if (lido && codigo == codigo_lido) {
        return;
    }
    if (codigo.empty()) {
        throw Falha(m_txtCodigo, L"Leia o código de barras, ou digite o SKU ou o código do produto.");
    }
    try {
        lido = conferencia.Ler(codigo);
    }
    catch (const ERPException& e) {
        throw Falha(m_txtCodigo, e.Mensagem());
    }
    codigo_lido = codigo;
    MostrarProduto();
}

void FrameConferirCompra::Procurar(void)
{
    const std::unique_ptr<FramePesquisa> pesquisa = ProcurarCadastroLookup("produto").pesquisa(this, database);
    if (pesquisa->ShowModal() != wxID_OK) {
        return;
    }
    lido = conferencia.DoProduto(pesquisa->Chave());
    codigo_lido = lido->sku.empty() ? lido->produto : lido->sku;
    m_txtCodigo->ChangeValue(codigo_lido);
    MostrarProduto();
    m_txtQuantidade->SetFocus();
    m_txtQuantidade->SelectAll();
}

void FrameConferirCompra::MostrarProduto(void)
{
    m_lblProduto->SetLabelText(!lido ? wxString(L"Nenhum produto") : lido->sku + "  " + lido->nome + (lido->embalagem.empty() ? wxString() :
        "  (" + lido->embalagem + " com " + Mostrar(lido->fator) + " " + lido->unidade + ")"));
    const bool controla = lido && lido->controle != "N";
    for (wxTextCtrl* campo : { m_txtLote, static_cast<wxTextCtrl*>(m_txtValidade) }) {
        if (!controla) {
            campo->ChangeValue(wxEmptyString);
        }
        campo->Enable(controla);
    }
    MostrarTotal();
}

void FrameConferirCompra::MostrarTotal(void)
{
    Decimal quantidade;
    const bool mostrar = lido && Decimal::Ler(m_txtQuantidade->GetValue(), quantidade);
    m_lblTotal->SetLabelText(!mostrar ? wxString() : lido->embalagem.empty() ? lido->unidade :
        lido->embalagem + " = " + Mostrar(quantidade * lido->fator) + " " + lido->unidade);
    Layout();
}

void FrameConferirCompra::Gravar(void)
{
    LerCodigo();
    Decimal quantidade;
    const wxString texto = m_txtQuantidade->GetValue().Strip(wxString::both);
    if (texto.Contains(".") || !Decimal::Ler(texto, quantidade) || quantidade.Sinal() <= 0) {
        throw Falha(m_txtQuantidade, L"Digite a quantidade, maior que zero. Use a vírgula para as casas decimais.");
    }
    ClassConferenciaCompra::Leitura leitura;
    leitura.produto = lido->produto;
    leitura.codigo = codigo_lido;
    leitura.quantidade = (quantidade * lido->fator).Arredondar(3);
    leitura.lote = m_txtLote->GetValue().Strip(wxString::both);
    try {
        const wxDateTime validade = m_txtValidade->Data();
        leitura.validade = validade.IsValid() ? wxString(validade.FormatISODate()) : wxString();
    }
    catch (const ERPException& e) {
        throw Falha(m_txtValidade, e.Mensagem());
    }
    if (lido->controle == "L" && leitura.lote.empty()) {
        m_txtLote->SetFocus();
    }
    else if (lido->controle == "V" && leitura.validade.empty()) {
        m_txtValidade->SetFocus();
    }
    conferencia.Registrar(id, leitura);
    Atualizar();
    Limpar();
}

void FrameConferirCompra::Limpar(void)
{
    lido.reset();
    codigo_lido.clear();
    m_txtCodigo->ChangeValue(wxEmptyString);
    m_txtQuantidade->ChangeValue("1");
    MostrarProduto();
    m_txtCodigo->SetFocus();
}

void FrameConferirCompra::Atualizar(void)
{
    leituras = conferencia.Leituras(id);
    DataSet dados;
    dados.colunas = { { "nome", false, "Produto" }, { "quantidade", true, "Quantidade" }, { "unidade", false, "UN" }, { "lote", false, "Lote" },
        { "validade", false, "Validade" }, { "codigo", false, L"Código lido" }, { "quem", false, "Quem contou" }, { "quando", false, "Quando" } };
    for (const ClassConferenciaCompra::Leitura& leitura : leituras) {
        dados.linhas.push_back({ leitura.nome, Mostrar(leitura.quantidade), leitura.unidade, leitura.lote,
            leitura.validade.empty() ? wxString() : DataNaTela(ClassConferenciaCompra::Json(leitura.validade.utf8_string())), leitura.codigo, leitura.quem, leitura.quando });
    }
    m_grid->SetDados(dados);
    if (!leituras.empty()) {
        m_grid->Marcar(0);
    }
}

void FrameConferirCompra::Excluir(void)
{
    const std::vector<int> linhas = m_grid->LinhasEscolhidas();
    if (linhas.empty()) {
        return;
    }
    if (wxMessageBox(linhas.size() == 1 ? wxString::Format(L"Deseja excluir a leitura de %s de \"%s\"?", Mostrar(leituras[linhas[0]].quantidade), leituras[linhas[0]].nome) :
            wxString::Format(L"Deseja excluir as %zu leituras selecionadas?", linhas.size()), L"Confirmação", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    for (const int linha : linhas) {
        conferencia.Excluir(id, leituras[linha].id);
    }
    Atualizar();
}

void FrameConferirCompra::Concluir(void)
{
    if (!m_txtCodigo->GetValue().Strip(wxString::both).empty()) {
        throw ERPException(L"Há uma leitura na tela que ainda não foi gravada. Grave, ou apague o código, antes de concluir.");
    }
    Atualizar(); // outra pessoa pode estar contando junto
    if (wxMessageBox(leituras.empty() ? wxString(L"Nada foi contado, e tudo o que está na nota vai aparecer como falta.\n\nDeseja concluir mesmo assim?") :
            wxString(L"A contagem vai ser comparada com a nota, e não poderá mais ser mudada.\n\nDeseja concluir?"), "Concluir",
            wxYES_NO | (leituras.empty() ? wxNO_DEFAULT : wxYES_DEFAULT) | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    if (conferencia.Concluir(id).empty()) {
        wxMessageBox(L"A contagem bate com a nota. A compra já pode ser efetivada.", "Concluir", wxOK | wxICON_INFORMATION, this);
    }
    else {
        FrameDiferencasCompra(this, database, id).ShowModal();
    }
    EndModal(wxID_OK);
}
