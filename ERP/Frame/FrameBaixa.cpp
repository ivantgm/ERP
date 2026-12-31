#include "FrameBaixa.h"
#include "Util.h"
#include <algorithm>

enum { COL_CONTA, COL_PESSOA, COL_VENCIMENTO, COL_ABERTO, COL_VALOR, COL_JUROS, COL_DESCONTO, COL_TARIFA, COL_TOTAL, COLUNAS };

static wxString Dinheiro(const Decimal& valor)
{
    return FormatarNumero(valor.Texto(2), 2);
}

FrameBaixa::FrameBaixa(wxWindow* parent, std::shared_ptr<ClassDatabase> database, bool pagar, const std::vector<wxString>& ids,
    const std::optional<ClassConciliacao::Linha>& linha_banco)
    : FrameBasico(parent, wxID_ANY, pagar ? "Pagar contas" : "Receber contas", wxDefaultPosition, wxDefaultSize,
        wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
    database(database), financeiro(*database), pagar(pagar), linha_banco(linha_banco)
{
    m_txtData = new DateTextCtrl(this);
    m_txtData->SetData(wxDateTime::Today());
    m_txtDocumento = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(140, -1)));
    m_txtDocumento->SetMaxLength(40);
    m_txtHistorico = new wxTextCtrl(this, wxID_ANY);
    m_txtHistorico->SetMaxLength(255);
    m_grid = new wxGrid(this, wxID_ANY, wxDefaultPosition, FromDIP(wxSize(980, 200)));
    m_grid->CreateGrid(static_cast<int>(ids.size()), COLUNAS);
    m_grid->SetRowLabelSize(0);
    m_grid->DisableDragRowSize();
    m_grid->SetTabBehaviour(wxGrid::Tab_Leave); // no fim da linha, segue para as formas de pagamento
    const std::vector<std::pair<const wchar_t*, int>> titulos_colunas = { { L"Conta", 60 }, { pagar ? L"Fornecedor" : L"Cliente", 250 },
        { L"Vencimento", 95 }, { L"Em aberto", 95 }, { pagar ? L"A pagar" : L"A receber", 95 }, { L"Juros", 85 }, { L"Desconto", 85 },
        { L"Tarifa", 85 }, { L"Total", 95 } };
    for (int i = 0; i < COLUNAS; i++) {
        m_grid->SetColLabelValue(i, titulos_colunas[i].first);
        m_grid->SetColSize(i, FromDIP(titulos_colunas[i].second));
    }
    for (int i = 0; i < m_grid->GetNumberRows(); i++) {
        for (int j = 0; j < COLUNAS; j++) {
            if (j < COL_VALOR || j == COL_TOTAL) {
                m_grid->SetReadOnly(i, j);
                m_grid->SetCellBackgroundColour(i, j, m_grid->GetLabelBackgroundColour());
            }
            if (j >= COL_ABERTO) {
                m_grid->SetCellAlignment(i, j, wxALIGN_RIGHT, wxALIGN_CENTER);
            }
        }
    }
    m_sizerFormas = new wxFlexGridSizer(5, FromDIP(wxSize(8, 6)));
    m_sizerFormas->AddGrowableCol(0);
    m_sizerFormas->AddGrowableCol(1);
    for (const wchar_t* titulo : { L"Forma de pagamento", L"Conta corrente", pagar ? L"Sai da conta em" : L"Entra na conta em", L"Valor", L"" }) {
        m_sizerFormas->Add(new wxStaticText(this, wxID_ANY, titulo));
    }
    m_btnOutra = new wxButton(this, wxID_ANY, "&Outra forma de pagamento");
    m_lblTotal = new wxStaticText(this, wxID_ANY, wxEmptyString);
    wxButton* ok = new wxButton(this, wxID_OK, "&Gravar");
    ok->SetDefault();

    wxBoxSizer* cima = new wxBoxSizer(wxHORIZONTAL);
    const auto campo = [&](const wxString& rotulo, wxWindow* controle, int proporcao) {
        cima->Add(new wxStaticText(this, wxID_ANY, rotulo), 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
        cima->Add(controle, proporcao, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);
    };
    campo(pagar ? "Data do pagamento:" : "Data do recebimento:", m_txtData, 0);
    campo("Documento:", m_txtDocumento, 0);
    campo(L"Histórico:", m_txtHistorico, 1);
    wxBoxSizer* botoes = new wxBoxSizer(wxHORIZONTAL);
    botoes->Add(m_btnOutra, 0, wxRIGHT, 12);
    botoes->Add(m_lblTotal, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    botoes->Add(ok);
    botoes->Add(new wxButton(this, wxID_CANCEL, "&Cancelar"), 0, wxLEFT, 8);
    wxBoxSizer* principal = new wxBoxSizer(wxVERTICAL);
    principal->Add(cima, 0, wxEXPAND | wxALL, 10);
    principal->Add(m_grid, 1, wxEXPAND | wxLEFT | wxRIGHT, 10);
    principal->Add(new wxStaticText(this, wxID_ANY, pagar ?
        L"Para pagar só uma parte, digite menos em A pagar: o resto continua em aberto." :
        L"Para receber só uma parte, digite menos em A receber: o resto continua em aberto."), 0, wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(m_sizerFormas, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    principal->Add(botoes, 0, wxEXPAND | wxALL, 10);

    LerTitulos(ids);
    LerFormasEContas();
    SetSizer(principal);
    IncluirLinha();
    if (linha_banco) {
        UsarLinhaDoBanco();
    }
    CentreOnParent();
    (linha_banco ? static_cast<wxWindow*>(m_txtDocumento) : m_txtData)->SetFocus();

    m_txtData->Bind(wxEVT_TEXT, [this](wxCommandEvent& event) {
        event.Skip();
        for (const auto& linha : linhas) {
            SugerirData(*linha);
        }
    });
    m_btnOutra->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        IncluirLinha();
        linhas.back()->forma->SetFocus();
    });
    m_grid->Bind(wxEVT_GRID_CELL_CHANGING, &FrameBaixa::OnMudando, this);
    m_grid->Bind(wxEVT_GRID_CELL_CHANGED, [this](wxGridEvent& event) { // no formato da tela
        MostrarTitulo(event.GetRow());
        Somar();
    });
    Bind(wxEVT_CHAR_HOOK, &FrameBaixa::OnTecla, this);
    Bind(wxEVT_BUTTON, &FrameBaixa::OnOk, this, wxID_OK);
}

void FrameBaixa::LerTitulos(const std::vector<wxString>& ids)
{
    bool primeira = true;
    for (const wxString& id : ids) {
        financeiro.ConferirEmAberto(id);
        const DataSet dados = database->Execute("SELECT m.valor, m.data_vencimento, p.nome, m.id_conta_corrente, m.tipo, m.parcela, m.parcelas, m.id_forma_pagamento, m.id_empresa "
            "FROM movimento_financeiro m LEFT JOIN pessoa p ON p.id = m.id_pessoa WHERE m.u_delete IS NULL AND m.id = " + database->Escapar(id));
        if (dados.linhas.empty() || dados.linhas[0][4] != (pagar ? "P" : "R")) {
            throw ERPException(wxString::Format(L"A conta %s não foi encontrada. Ela pode ter sido excluída.", id));
        }
        const std::vector<wxString>& conta = dados.linhas[0];
        ClassFinanceiro::TituloBaixa titulo;
        titulo.id = id;
        Decimal::Ler(conta[0], titulo.aberto);
        titulo.aberto = pagar ? -titulo.aberto : titulo.aberto;
        titulo.valor = titulo.aberto;
        titulos.push_back(titulo);
        const int linha = static_cast<int>(titulos.size()) - 1;
        m_grid->SetCellValue(linha, COL_CONTA, id);
        m_grid->SetCellValue(linha, COL_PESSOA, conta[2] + (conta[6] == "1" ? wxString() : " (" + conta[5] + " de " + conta[6] + ")"));
        m_grid->SetCellValue(linha, COL_VENCIMENTO, DateTextCtrl::DataParaTexto(DateTextCtrl::DataDoJson(conta[1])));
        m_grid->SetCellValue(linha, COL_ABERTO, Dinheiro(titulo.aberto));
        MostrarTitulo(linha);
        conta_padrao = primeira || conta_padrao == conta[3] ? conta[3] : wxString();
        forma_padrao = primeira || forma_padrao == conta[7] ? conta[7] : wxString();
        empresas.insert(conta[8]);
        primeira = false;
    }
    m_grid->SetGridCursor(0, COL_VALOR);
}

void FrameBaixa::LerFormasEContas(void)
{
    for (const auto& linha : database->Execute("SELECT id, nome, id_conta_corrente, dias_credito FROM forma_pagamento WHERE u_delete IS NULL "
        "AND ativo = 1 ORDER BY id").linhas) {
        long dias = 0;
        linha[3].ToLong(&dias);
        formas.push_back({ linha[0], linha[2], static_cast<int>(dias) });
        nomes_formas.Add(linha[1]);
    }
    wxString servem; // sem nenhuma empresa, a conta e de todas
    for (const wxString& empresa : empresas) {
        servem += " AND (NOT EXISTS(SELECT 1 FROM conta_corrente_empresa e WHERE e.u_delete IS NULL AND e.id_conta_corrente = c.id) OR "
            "EXISTS(SELECT 1 FROM conta_corrente_empresa e WHERE e.u_delete IS NULL AND e.id_conta_corrente = c.id AND e.id_empresa = " +
            database->Escapar(empresa) + "))";
    }
    for (const auto& linha : database->Execute("SELECT c.id, c.nome FROM conta_corrente c WHERE c.u_delete IS NULL AND c.ativo = 1" + servem +
        (linha_banco ? " AND c.id = " + database->Escapar(linha_banco->conta) : wxString()) + " ORDER BY c.nome").linhas) {
        contas.push_back(linha[0]);
        nomes_contas.Add(linha[1]);
    }
    if (formas.empty() || contas.empty()) {
        throw ERPException(formas.empty() ? L"Cadastre antes uma forma de pagamento, em Cadastros > Financeiro." :
            L"Nenhuma conta corrente ativa pode ser usada por estas empresas. Veja em Cadastros > Financeiro > Contas correntes.");
    }
}

void FrameBaixa::MostrarTitulo(int linha)
{
    const ClassFinanceiro::TituloBaixa& titulo = titulos[linha];
    const auto ajuste = [](const Decimal& valor) { return valor.Sinal() == 0 ? wxString() : Dinheiro(valor); };
    m_grid->SetCellValue(linha, COL_VALOR, Dinheiro(titulo.valor));
    m_grid->SetCellValue(linha, COL_JUROS, ajuste(titulo.juros));
    m_grid->SetCellValue(linha, COL_DESCONTO, ajuste(titulo.desconto));
    m_grid->SetCellValue(linha, COL_TARIFA, ajuste(titulo.tarifa));
    m_grid->SetCellValue(linha, COL_TOTAL, Dinheiro(ClassFinanceiro::Total(titulo, pagar)));
}

void FrameBaixa::Mudar(int linha, int coluna, const wxString& texto)
{
    const Decimal novo = ClassFinanceiro::LerValor(texto);
    ClassFinanceiro::TituloBaixa& titulo = titulos[linha];
    if (coluna == COL_VALOR && (novo.Sinal() == 0 || novo > titulo.aberto)) {
        throw ERPException(novo.Sinal() == 0 ? L"O valor precisa ser maior que zero." :
            L"O valor passa do que está em aberto. O que for a mais vai em Juros.");
    }
    (coluna == COL_VALOR ? titulo.valor : coluna == COL_JUROS ? titulo.juros : coluna == COL_DESCONTO ? titulo.desconto : titulo.tarifa) = novo;
}

void FrameBaixa::IncluirLinha(void)
{
    linhas.push_back(std::make_unique<Linha>());
    Linha* linha = linhas.back().get();
    linha->forma = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, nomes_formas);
    linha->conta = new wxChoice(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, nomes_contas);
    linha->data = new DateTextCtrl(this);
    linha->valor = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, FromDIP(wxSize(120, -1)), wxTE_RIGHT);
    linha->tirar = new wxButton(this, wxID_ANY, "Tirar");
    m_sizerFormas->Add(linha->forma, 0, wxEXPAND);
    m_sizerFormas->Add(linha->conta, 0, wxEXPAND);
    m_sizerFormas->Add(linha->data, 0, wxALIGN_CENTER_VERTICAL);
    m_sizerFormas->Add(linha->valor, 0, wxALIGN_CENTER_VERTICAL);
    m_sizerFormas->Add(linha->tirar, 0, wxALIGN_CENTER_VERTICAL);
    for (wxWindow* controle : std::initializer_list<wxWindow*>{ linha->forma, linha->conta, linha->data, linha->valor, linha->tirar }) {
        controle->MoveBeforeInTabOrder(m_btnOutra);
    }
    if (linhas.size() == 1) {
        for (size_t i = 0; i < formas.size(); i++) {
            if (formas[i].id == forma_padrao) {
                linha->forma->SetSelection(static_cast<int>(i));
            }
        }
    }
    SugerirConta(*linha);
    SugerirData(*linha);

    linha->forma->Bind(wxEVT_CHOICE, [this, linha](wxCommandEvent&) {
        SugerirConta(*linha);
        SugerirData(*linha);
    });
    linha->data->Bind(wxEVT_TEXT, [linha](wxCommandEvent& event) {
        event.Skip();
        linha->data_digitada = !linha->data->IsEmpty();
    });
    linha->valor->Bind(wxEVT_TEXT, [this, linha](wxCommandEvent& event) {
        event.Skip();
        linha->valor_digitado = !linha->valor->IsEmpty();
        Somar();
    });
    linha->valor->Bind(wxEVT_KILL_FOCUS, [this, linha](wxFocusEvent& event) {
        event.Skip();
        try {
            if (linha->valor->IsEmpty()) {
                CallAfter([this] { Somar(); }); // volta a acompanhar o que falta
            }
            else {
                linha->valor->ChangeValue(Dinheiro(ClassFinanceiro::LerValor(linha->valor->GetValue())));
            }
        }
        catch (const ERPException&) {
            // Quem avisa e o Gravar.
        }
    });
    linha->tirar->Bind(wxEVT_BUTTON, [this, linha](wxCommandEvent&) { CallAfter([this, linha] { TirarLinha(linha); }); }); // o botao ainda esta em uso
    linhas[0]->tirar->Enable(linhas.size() > 1);
    Somar();
    GetSizer()->SetSizeHints(this);
}

void FrameBaixa::UsarLinhaDoBanco(void)
{
    const Decimal valor = linha_banco->valor.Sinal() < 0 ? -linha_banco->valor : linha_banco->valor;
    const wxDateTime data = DateTextCtrl::DataDoJson(linha_banco->data);
    Linha& linha = *linhas[0];
    m_txtData->SetData(data);
    m_txtDocumento->ChangeValue(linha_banco->documento);
    m_txtHistorico->ChangeValue(linha_banco->historico);
    linha.conta->SetSelection(0); // a unica
    linha.data->SetData(data);
    linha.data_digitada = true;
    linha.valor->ChangeValue(Dinheiro(valor));
    linha.valor_digitado = true;
    for (wxWindow* controle : std::initializer_list<wxWindow*>{ m_txtData, linha.conta, linha.data, linha.valor, m_btnOutra }) {
        controle->Disable();
    }
    if (titulos.size() == 1) { // a parte que foi paga, ou os juros
        ClassFinanceiro::TituloBaixa& titulo = titulos[0];
        titulo.juros = valor > titulo.aberto ? valor - titulo.aberto : Decimal();
        titulo.valor = valor < titulo.aberto ? valor : titulo.aberto;
        MostrarTitulo(0);
    }
    Somar();
}

void FrameBaixa::TirarLinha(Linha* linha)
{
    const auto achada = std::find_if(linhas.begin(), linhas.end(), [linha](const auto& item) { return item.get() == linha; });
    if (achada == linhas.end() || linhas.size() == 1) {
        return;
    }
    for (wxWindow* controle : std::initializer_list<wxWindow*>{ linha->forma, linha->conta, linha->data, linha->valor, linha->tirar }) {
        controle->Destroy();
    }
    linhas.erase(achada);
    linhas[0]->tirar->Enable(linhas.size() > 1);
    linhas[0]->forma->SetFocus();
    Somar();
    Layout();
}

// A da forma de pagamento, a que ja estava nas contas escolhidas ou, se so ha uma, ela. Com a forma que
// ja estava nas contas, a conta corrente delas vem antes.
void FrameBaixa::SugerirConta(Linha& linha)
{
    const int forma = linha.forma->GetSelection();
    const wxString da_forma = forma == wxNOT_FOUND ? wxString() : formas[forma].conta;
    const bool prevista = forma != wxNOT_FOUND && formas[forma].id == forma_padrao;
    for (const wxString& conta : { prevista ? conta_padrao : da_forma, prevista ? da_forma : conta_padrao, contas.size() == 1 ? contas[0] : wxString() }) {
        const auto achada = std::find(contas.begin(), contas.end(), conta);
        if (achada != contas.end()) {
            linha.conta->SetSelection(static_cast<int>(achada - contas.begin()));
            return;
        }
    }
}

void FrameBaixa::SugerirData(Linha& linha)
{
    if (linha.data_digitada) {
        return;
    }
    try {
        const wxDateTime data = m_txtData->Data();
        const int forma = linha.forma->GetSelection();
        if (data.IsValid()) {
            linha.data->SetData(DateTextCtrl::DataDoJson(financeiro.DataDoCredito(data.FormatISODate(), forma == wxNOT_FOUND ? 0 : formas[forma].dias)));
        }
    }
    catch (const ERPException&) {
        // Ainda esta digitando a data.
    }
}

Decimal FrameBaixa::Total(void) const
{
    Decimal total;
    for (const ClassFinanceiro::TituloBaixa& titulo : titulos) {
        total += ClassFinanceiro::Total(titulo, pagar);
    }
    return total;
}

void FrameBaixa::Somar(void)
{
    const Decimal total = Total();
    Linha* automatica = nullptr;
    for (const auto& linha : linhas) {
        if (!linha->valor_digitado) {
            automatica = linha.get(); // a ultima
        }
    }
    wxString texto = "Total: " + Dinheiro(total);
    try {
        Decimal falta = total;
        for (const auto& linha : linhas) {
            falta = falta - (linha.get() == automatica ? Decimal() : ClassFinanceiro::LerValor(linha->valor->GetValue()));
        }
        if (automatica && !automatica->valor->HasFocus()) {
            automatica->valor->ChangeValue(falta.Sinal() > 0 ? Dinheiro(falta) : wxString());
            falta = falta.Sinal() > 0 ? Decimal() : falta;
        }
        if (falta.Sinal() != 0) {
            texto += wxString::Format(falta.Sinal() > 0 ? L". Faltam %s" : L". Sobram %s", Dinheiro(falta.Sinal() > 0 ? falta : -falta));
        }
    }
    catch (const ERPException&) {
        // Ainda esta digitando o valor.
    }
    m_lblTotal->SetLabel(texto);
}

ClassFinanceiro::Baixa FrameBaixa::LerTela(void) const
{
    ClassFinanceiro::Baixa baixa;
    const wxDateTime data = m_txtData->Data();
    if (!data.IsValid()) {
        throw ERPException(pagar ? L"Informe a data do pagamento." : L"Informe a data do recebimento.");
    }
    baixa.pagar = pagar;
    baixa.data = data.FormatISODate();
    baixa.documento = m_txtDocumento->GetValue().Strip(wxString::both);
    baixa.historico = m_txtHistorico->GetValue().Strip(wxString::both);
    baixa.titulos = titulos;
    for (const auto& linha : linhas) {
        const int forma = linha->forma->GetSelection(), conta = linha->conta->GetSelection();
        const wxDateTime dia = linha->data->Data();
        if (!dia.IsValid()) {
            throw ERPException(pagar ? L"Informe quando o dinheiro sai da conta corrente." : L"Informe quando o dinheiro entra na conta corrente.");
        }
        baixa.pagamentos.push_back({ forma == wxNOT_FOUND ? wxString() : formas[forma].id, conta == wxNOT_FOUND ? wxString() : contas[conta],
            dia.FormatISODate(), ClassFinanceiro::LerValor(linha->valor->GetValue()) });
    }
    return baixa;
}

void FrameBaixa::OnMudando(wxGridEvent& event)
{
    try {
        Mudar(event.GetRow(), event.GetCol(), event.GetString());
    }
    catch (const ERPException& e) {
        event.Veto(); // volta o que estava
        const wxString mensagem = e.Mensagem();
        CallAfter([this, mensagem] { wxMessageBox(mensagem, "Erro", wxOK | wxICON_ERROR, this); }); // a celula ainda esta mudando
    }
}

// O Esc com uma celula aberta so desiste dela, e nao fecha a janela.
void FrameBaixa::OnTecla(wxKeyEvent& event)
{
    if (event.GetKeyCode() == WXK_ESCAPE && m_grid->IsCellEditControlShown()) {
        wxGridCellEditor* editor = m_grid->GetCellEditor(m_grid->GetGridCursorRow(), m_grid->GetGridCursorCol());
        editor->Reset(); // volta o que estava
        editor->DecRef();
        m_grid->DisableCellEditControl();
        return;
    }
    event.Skip();
}

void FrameBaixa::OnOk(wxCommandEvent&)
{
    m_grid->DisableCellEditControl(); // aproveita o que esta sendo digitado
    try {
        const ClassFinanceiro::Baixa baixa = LerTela();
        wxString pergunta;
        for (const wxString& aviso : financeiro.AvisosDaBaixa(baixa)) {
            pergunta += aviso + "\n";
        }
        if (!pergunta.empty() && wxMessageBox(pergunta + "\nDeseja gravar assim mesmo?", L"Confirmação", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION,
            this) != wxYES) {
            return;
        }
        wxBusyCursor ampulheta;
        financeiro.Baixar(baixa, [&](const std::vector<wxString>& pagos) {
            if (linha_banco) {
                ClassConciliacao conciliacao(*database);
                conciliacao.Ligar(linha_banco->id, conciliacao.ComAjustes(pagos));
            }
        });
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
        return;
    }
    EndModal(wxID_OK);
}
