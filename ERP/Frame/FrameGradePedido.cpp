#include "FrameGradePedido.h"
#include "Util.h"
#include <algorithm>

using Json = FrameGradePedido::Json;
using Caminho = Json::json_pointer;
using Produto = ClassGradePedido::Produto;

static wxString Mostrar(const Decimal& quantidade)
{
    return quantidade.Sinal() == 0 ? wxString() : FormatarNumero(quantidade.Texto(0), 0);
}

FrameGradePedido::FrameGradePedido(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const ClassCadastro& cadastro, const Json& pedido, const wxString& produto)
    : FrameBasico(parent, wxID_ANY, "Grade de produtos", wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER | wxMAXIMIZE_BOX),
    grade(*database), cadastro(cadastro), pedido(pedido)
{
    if (TextoDoJson(pedido.at(Caminho("/fornecedor/id"))).empty()) {
        throw ERPException(L"Escolha antes o fornecedor. O código e a unidade de cada item dependem dele.");
    }
    wxBoxSizer* cima = new wxBoxSizer(wxHORIZONTAL);
    const auto coluna = [&](wxStaticText*& titulo, const wxString& texto, const std::function<wxWindow*(void)>& criar) { // o titulo antes, para o atalho dele
        wxBoxSizer* caixa = new wxBoxSizer(wxVERTICAL);
        titulo = new wxStaticText(this, wxID_ANY, texto);
        caixa->Add(titulo, 0, wxBOTTOM, 2);
        caixa->Add(criar(), 0, wxEXPAND);
        cima->Add(caixa, 0, wxRIGHT, 8);
    };
    const auto escolha = [&](wxChoice*& controle) {
        return [&] { return controle = new wxChoice(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(130, -1))); };
    };
    wxStaticText* titulo;
    coluna(titulo, L"&Família", [&] { return m_choFamilia = new LookupChoice(this, database, "produto_familia", L"(escolha a família)", [this] { TrocarFamilia(); }); });
    coluna(m_lblLinhas, "&Linhas", escolha(m_choLinhas));
    coluna(m_lblColunas, "Colu&nas", escolha(m_choColunas));
    coluna(m_lblOutra, "Outra", escolha(m_choOutra));
    coluna(titulo, L"Valor &unitário dos novos", [&] { return m_txtValor = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(130, -1))); });
    m_txtValor->SetToolTip(L"Vai para os itens que a grade incluir e para os que ainda estão sem valor. Para mudar o valor de um só, abra o item.");

    m_grid = new wxGrid(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(820, 300)));
    m_grid->CreateGrid(0, 0);
    m_grid->DisableDragRowSize();
    m_lblProduto = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END | wxST_NO_AUTORESIZE);
    m_lblAviso = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END | wxST_NO_AUTORESIZE);
    m_lblResumo = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblResumo->SetFont(m_lblResumo->GetFont().Bold());
    wxButton* ok = new wxButton(this, wxID_OK, "&Confirmar");
    ok->SetDefault();
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(m_lblResumo, 1, wxALIGN_CENTER_VERTICAL);
    botoes->Add(ok, 0, wxRIGHT, 8);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Voltar"));
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(cima, 0, wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(m_grid, 1, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(m_lblProduto, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 12);
    principal->Add(m_lblAviso, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 4);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 12);

    m_txtValor->Bind(wxEVT_TEXT, [this](wxCommandEvent&) {
        if (!atual.empty()) {
            Agora().valor = m_txtValor->GetValue();
        }
    });
    m_choLinhas->Bind(wxEVT_CHOICE, [this](wxCommandEvent& event) { TrocarLugar(&Estado::linhas, event.GetSelection()); });
    m_choColunas->Bind(wxEVT_CHOICE, [this](wxCommandEvent& event) { TrocarLugar(&Estado::colunas, event.GetSelection()); });
    m_choOutra->Bind(wxEVT_CHOICE, [this](wxCommandEvent& event) {
        m_grid->DisableCellEditControl();
        Agora().valor_da_outra = event.GetSelection();
        Montar();
    });
    m_grid->Bind(wxEVT_GRID_SELECT_CELL, [this](wxGridEvent& event) {
        event.Skip();
        MostrarProduto(event.GetRow(), event.GetCol());
    });
    m_grid->Bind(wxEVT_GRID_TABBING, &FrameGradePedido::OnTab, this);
    m_grid->Bind(wxEVT_GRID_CELL_CHANGING, &FrameGradePedido::OnMudando, this);
    m_grid->Bind(wxEVT_GRID_CELL_CHANGED, [this](wxGridEvent& event) {
        const Produto* mudado = ProdutoEm(event.GetRow(), event.GetCol());
        m_grid->SetCellValue(event.GetRow(), event.GetCol(), mudado ? Mostrar(Agora().quantidades.at(mudado->id)) : wxString()); // no formato da tela
        Somar();
    });
    Bind(wxEVT_CHAR_HOOK, &FrameGradePedido::OnTecla, this);
    Bind(wxEVT_BUTTON, &FrameGradePedido::OnOk, this, wxID_OK);

    for (const auto& [id, nome] : grade.Familias(pedido)) {
        m_choFamilia->Incluir(id, nome);
    }
    MostrarOpcoes();
    Montar();
    SetSizerAndFit(principal);
    CentreOnParent();
    m_choFamilia->SetFocus();
    const wxString familia = produto.empty() ? wxString() : grade.FamiliaDoProduto(produto);
    if (!familia.empty()) {
        try {
            grade.Ler(familia, pedido);
            m_choFamilia->Selecionar(familia);
        }
        catch (const ERPException&) { // esta familia nao tem grade: a pessoa escolhe outra
        }
    }
}

// ---- A familia

void FrameGradePedido::TrocarFamilia(void)
{
    m_grid->DisableCellEditControl(); // aproveita o que esta sendo digitado
    const wxString escolhida = m_choFamilia->Chave();
    try {
        if (!escolhida.empty() && estados.count(escolhida) == 0) {
            Estado estado;
            estado.familia = grade.Ler(escolhida, pedido);
            for (const Produto& produto : estado.familia.produtos) {
                estado.antes[produto.id] = ClassGradePedido::Procurar(pedido, produto.id);
                estado.quantidades[produto.id] = estado.antes[produto.id].quantidade;
            }
            estados[escolhida] = estado;
        }
        atual = escolhida;
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), L"Atenção", wxOK | wxICON_INFORMATION, this);
        m_choFamilia->Selecionar(atual);
        return;
    }
    m_txtValor->ChangeValue(atual.empty() ? wxString() : Agora().valor);
    MostrarOpcoes();
    Montar();
    if (!atual.empty()) {
        m_grid->SetFocus();
    }
}

void FrameGradePedido::MostrarOpcoes(void)
{
    const size_t quantas = atual.empty() ? 0 : Agora().familia.opcoes.size();
    const auto preencher = [&](wxStaticText* titulo, wxChoice* controle, bool aparece, const std::vector<wxString>& valores, size_t escolhido) {
        titulo->Show(aparece);
        controle->Show(aparece);
        controle->Clear();
        for (const wxString& valor : valores) {
            controle->Append(wxControl::EscapeMnemonics(valor));
        }
        if (aparece) {
            controle->SetSelection(static_cast<int>(escolhido));
        }
    };
    std::vector<wxString> nomes;
    for (size_t i = 0; i < quantas; i++) {
        nomes.push_back(Agora().familia.opcoes[i].nome);
    }
    preencher(m_lblLinhas, m_choLinhas, quantas > 1, nomes, quantas > 1 ? Agora().linhas : 0);
    preencher(m_lblColunas, m_choColunas, quantas > 1, nomes, quantas > 1 ? Agora().colunas : 0);
    preencher(m_lblOutra, m_choOutra, quantas > 2, quantas > 2 ? Agora().familia.opcoes[Agora().outra].valores : std::vector<wxString>(), quantas > 2 ? Agora().valor_da_outra : 0);
    if (quantas > 2) {
        m_lblOutra->SetLabel(wxControl::EscapeMnemonics(Agora().familia.opcoes[Agora().outra].nome));
    }
    m_txtValor->Enable(quantas > 0);
    const size_t fora = atual.empty() ? 0 : Agora().familia.fora.size();
    wxString aviso;
    for (size_t i = 0; i < fora; i++) {
        aviso += (i == 0 ? "" : ", ") + Agora().familia.fora[i];
    }
    m_lblAviso->SetLabelText(aviso.empty() ? wxString() : L"Fora da tabela, por terem as mesmas opções de outro produto: " + aviso + ".");
    Layout();
}

void FrameGradePedido::TrocarLugar(size_t Estado::* lugar, int opcao)
{
    m_grid->DisableCellEditControl();
    Estado& estado = Agora();
    const size_t antes = estado.*lugar, nova = opcao;
    for (size_t Estado::* outro : { &Estado::linhas, &Estado::colunas, &Estado::outra }) {
        if (estado.*outro == nova) {
            estado.*outro = antes;
            estado.valor_da_outra = outro == &Estado::outra ? 0 : estado.valor_da_outra;
        }
    }
    estado.*lugar = nova;
    MostrarOpcoes();
    Montar();
}

// ---- A tabela. A ultima linha e a ultima coluna sao os totais. Com uma opcao so, ha uma coluna, sem o total dela.

const Produto* FrameGradePedido::ProdutoEm(int linha, int coluna)
{
    if (atual.empty() || linha < 0 || coluna < 0) {
        return nullptr;
    }
    const Estado& estado = Agora();
    std::vector<size_t> valores(estado.familia.opcoes.size());
    valores[estado.linhas] = linha;
    if (valores.size() > 1) {
        valores[estado.colunas] = coluna;
    }
    else if (coluna > 0) {
        return nullptr;
    }
    if (valores.size() > 2) {
        valores[estado.outra] = estado.valor_da_outra;
    }
    const auto& produtos = estado.familia.produtos;
    const auto produto = std::find_if(produtos.begin(), produtos.end(), [&](const Produto& outro) { return outro.valores == valores; });
    return produto == produtos.end() ? nullptr : &*produto;
}

void FrameGradePedido::Montar(void)
{
    m_grid->BeginBatch();
    const auto mudar = [](int tem, int precisa, const std::function<void(int)>& incluir, const std::function<void(int)>& tirar) {
        if (tem > 0) {
            tirar(tem);
        }
        if (precisa > 0) {
            incluir(precisa);
        }
    };
    const bool duas = !atual.empty() && Agora().familia.opcoes.size() > 1;
    const std::vector<wxString> linhas = atual.empty() ? std::vector<wxString>() : Agora().familia.opcoes[Agora().linhas].valores;
    const std::vector<wxString> colunas = duas ? Agora().familia.opcoes[Agora().colunas].valores : atual.empty() ? std::vector<wxString>() : std::vector<wxString>{ "Quantidade" };
    const int total_linhas = atual.empty() ? 0 : static_cast<int>(linhas.size()) + 1, total_colunas = static_cast<int>(colunas.size()) + (duas ? 1 : 0);
    mudar(m_grid->GetNumberRows(), total_linhas, [this](int n) { m_grid->AppendRows(n); }, [this](int n) { m_grid->DeleteRows(0, n); });
    mudar(m_grid->GetNumberCols(), total_colunas, [this](int n) { m_grid->AppendCols(n); }, [this](int n) { m_grid->DeleteCols(0, n); });
    m_grid->SetCornerLabelValue(duas ? Agora().familia.opcoes[Agora().linhas].nome + " / " + Agora().familia.opcoes[Agora().colunas].nome :
        atual.empty() ? wxString() : Agora().familia.opcoes[0].nome);
    for (int i = 0; i < total_linhas; i++) {
        m_grid->SetRowLabelValue(i, i < static_cast<int>(linhas.size()) ? linhas[i] : wxString("Total"));
    }
    for (int j = 0; j < total_colunas; j++) {
        m_grid->SetColLabelValue(j, j < static_cast<int>(colunas.size()) ? colunas[j] : wxString("Total"));
    }
    wxGridCellCoords primeira;
    for (int i = 0; i < total_linhas; i++) {
        for (int j = 0; j < total_colunas; j++) {
            m_grid->SetCellAlignment(i, j, wxALIGN_RIGHT, wxALIGN_CENTER);
            const Produto* produto = ProdutoEm(i, j);
            if (!produto) {
                m_grid->SetReadOnly(i, j);
                m_grid->SetCellBackgroundColour(i, j, m_grid->GetLabelBackgroundColour());
                continue;
            }
            m_grid->SetCellValue(i, j, Mostrar(Agora().quantidades.at(produto->id)));
            primeira = primeira == wxGridNoCellCoords ? wxGridCellCoords(i, j) : primeira;
        }
    }
    m_grid->SetRowLabelSize(wxGRID_AUTOSIZE);
    int largura = 0; // a do canto nao entra na automatica
    const wxFont fonte = m_grid->GetLabelFont();
    m_grid->GetTextExtent(m_grid->GetCornerLabelValue(), &largura, nullptr, nullptr, nullptr, &fonte);
    m_grid->SetRowLabelSize(std::max(m_grid->GetRowLabelSize(), largura + FromDIP(12)));
    for (int j = 0; j < total_colunas; j++) {
        m_grid->AutoSizeColLabelSize(j);
        m_grid->SetColSize(j, std::max(m_grid->GetColSize(j), FromDIP(80)));
    }
    m_grid->EndBatch();
    Somar();
    if (primeira != wxGridNoCellCoords) {
        m_grid->SetGridCursor(primeira);
        m_grid->MakeCellVisible(primeira);
    }
    MostrarProduto(primeira.GetRow(), primeira.GetCol());
}

std::vector<ClassGradePedido::Mudanca> FrameGradePedido::Mudancas(const Estado& estado) const
{
    std::vector<ClassGradePedido::Mudanca> mudancas;
    for (const Produto& produto : estado.familia.produtos) { // na ordem dos valores
        const Decimal& quantidade = estado.quantidades.at(produto.id);
        if (quantidade != estado.antes.at(produto.id).quantidade) {
            mudancas.push_back({ produto.id, quantidade });
        }
    }
    return mudancas;
}

void FrameGradePedido::Somar(void)
{
    if (atual.empty()) {
        m_lblResumo->SetLabel(wxEmptyString);
        return;
    }
    const int linhas = m_grid->GetNumberRows() - 1, colunas = m_grid->GetNumberCols();
    std::vector<Decimal> das_colunas(colunas);
    for (int i = 0; i < linhas; i++) {
        Decimal da_linha;
        for (int j = 0; j < colunas; j++) {
            if (const Produto* produto = ProdutoEm(i, j)) {
                const Decimal& quantidade = Agora().quantidades.at(produto->id);
                da_linha += quantidade;
                das_colunas[j] += quantidade;
            }
        }
        if (colunas > 1) {
            das_colunas.back() += da_linha;
            m_grid->SetCellValue(i, colunas - 1, Mostrar(da_linha));
        }
    }
    for (int j = 0; j < colunas; j++) {
        m_grid->SetCellValue(linhas, j, Mostrar(das_colunas[j]));
    }

    size_t novos = 0, mudados = 0, tirados = 0;
    for (const auto& [id, estado] : estados) { // de todas as familias
        for (const ClassGradePedido::Mudanca& mudanca : Mudancas(estado)) {
            (mudanca.quantidade.Sinal() == 0 ? tirados : estado.antes.at(mudanca.produto).itens == 0 ? novos : mudados)++;
        }
    }
    wxString texto;
    const auto juntar = [&](size_t quantos, const wxString& um, const wxString& varios) {
        if (quantos > 0) {
            texto += (texto.empty() ? "" : ", ") + wxString::Format("%zu ", quantos) + (quantos == 1 ? um : varios);
        }
    };
    juntar(novos, "item novo", "itens novos");
    juntar(mudados, "item mudado", "itens mudados");
    juntar(tirados, "item tirado", "itens tirados");
    m_lblResumo->SetLabel(texto.empty() ? wxString("Nada mudou ainda") : texto);
}

// O que e, e em que unidade digitar: pode ser a caixa do fornecedor.
void FrameGradePedido::MostrarProduto(int linha, int coluna)
{
    const Produto* produto = ProdutoEm(linha, coluna);
    if (!produto) {
        m_lblProduto->SetLabel(wxEmptyString);
        return;
    }
    if (descricoes.count(produto->id) == 0) {
        try {
            const Json item = grade.LerItem(cadastro, pedido, produto->id);
            const wxString fator = Mostrar(Decimal::DoJson(item.at("fator"))), ultimo = TextoDoJson(item.at("ultimo_preco"));
            descricoes[produto->id] = produto->sku + " - " + produto->nome + ". Quantidade em " + TextoDoJson(item.at("unidade")) +
                (fator == "1" || fator.empty() ? wxString() : " com " + fator + " " + TextoDoJson(item.at(Caminho("/produto/un")))) + "." +
                (ultimo.empty() ? wxString() : ultimo.StartsWith("Nenhuma") ? " " + ultimo : L" Último preço: " + ultimo);
        }
        catch (const ERPException& e) {
            descricoes[produto->id] = e.Mensagem();
        }
    }
    m_lblProduto->SetLabelText(descricoes.at(produto->id));
}

void FrameGradePedido::OnMudando(wxGridEvent& event)
{
    const Produto* produto = ProdutoEm(event.GetRow(), event.GetCol());
    if (!produto) {
        event.Veto();
        return;
    }
    const wxString digitado = wxString(event.GetString()).Strip(wxString::both);
    Decimal quantidade;
    try {
        if (!digitado.empty() && !Decimal::Ler(digitado, quantidade)) {
            throw ERPException(L"Digite a quantidade, ou deixe vazio se este produto não vai no pedido.");
        }
        ClassGradePedido::ConferirQuantidade(Agora().antes.at(produto->id), quantidade);
        Agora().quantidades[produto->id] = quantidade;
    }
    catch (const ERPException& e) {
        event.Veto(); // volta o que estava
        recusou = true;
        const wxString erro = e.Mensagem();
        CallAfter([this, erro] { wxMessageBox(erro, "Erro", wxOK | wxICON_ERROR, this); }); // a celula ainda esta mudando
    }
}

void FrameGradePedido::OnTab(wxGridEvent& event)
{
    const int passo = event.ShiftDown() ? -1 : 1, colunas = m_grid->GetNumberCols(), total = m_grid->GetNumberRows() * colunas;
    recusou = false;
    m_grid->DisableCellEditControl(); // aproveita o que esta sendo digitado
    if (recusou) {
        return; // fica nesta celula
    }
    for (int i = total == 0 ? -1 : m_grid->GetGridCursorRow() * colunas + m_grid->GetGridCursorCol() + passo; i >= 0 && i < total; i += passo) {
        if (ProdutoEm(i / colunas, i % colunas)) { // pula os totais e o que nao existe
            m_grid->GoToCell(i / colunas, i % colunas);
            return;
        }
    }
    wxWindow* fora = passo > 0 ? FindWindow(wxID_OK) : m_txtValor->IsEnabled() ? static_cast<wxWindow*>(m_txtValor) : m_choFamilia;
    fora->SetFocus();
}

// O Esc com uma celula aberta so desiste dela, e nao fecha a janela.
void FrameGradePedido::OnTecla(wxKeyEvent& event)
{
    if (event.GetKeyCode() == WXK_ESCAPE && m_grid->IsCellEditControlShown()) {
        wxGridCellEditor* editor = m_grid->GetCellEditor(m_grid->GetGridCursorRow(), m_grid->GetGridCursorCol());
        editor->Reset();
        editor->DecRef();
        m_grid->DisableCellEditControl();
        return;
    }
    event.Skip();
}

void FrameGradePedido::OnOk(wxCommandEvent&)
{
    recusou = false;
    m_grid->DisableCellEditControl(); // aproveita o que esta sendo digitado
    if (recusou) {
        return; // a mensagem ja vai aparecer
    }
    try {
        const wxBusyCursor espera;
        Json pronto = pedido;
        for (const auto& [id, estado] : estados) {
            const std::vector<ClassGradePedido::Mudanca> mudancas = Mudancas(estado);
            const wxString digitado = wxString(estado.valor).Strip(wxString::both);
            Decimal valor;
            if (!mudancas.empty() && !digitado.empty() && (!Decimal::Ler(digitado, valor) || valor.Sinal() < 0)) {
                m_choFamilia->Selecionar(id);
                m_txtValor->SetFocus();
                throw ERPException(L"O valor unitário não é válido.");
            }
            grade.Aplicar(cadastro, pronto, mudancas, digitado.empty() ? std::nullopt : std::optional<Decimal>(valor));
        }
        pedido = pronto;
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        return;
    }
    EndModal(wxID_OK);
}
