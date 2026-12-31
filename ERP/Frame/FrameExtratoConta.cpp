#include "FrameExtratoConta.h"
#include "ClassConsultaFinanceira.h"
#include "FrameLancamentos.h"
#include "Util.h"

FrameExtratoConta::FrameExtratoConta(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
    : FramePesquisa(parent, "lancamento_avulso", database), financeiro(*database)
{
    SetTitle("Extrato de contas");
    SetRotuloEscolher("A&brir...");
    FindWindow(wxID_CANCEL)->SetLabel("&Fechar");
    Tabela()->SetNomeArquivo("Extrato");
    AdicionarFiltro(new wxStaticText(this, wxID_ANY, "Conta corrente:"));
    m_choConta = new wxChoice(this, wxID_ANY);
    for (const auto& linha : database->Execute("SELECT id, nome, ativo FROM conta_corrente WHERE u_delete IS NULL ORDER BY ativo DESC, nome").linhas) {
        contas.push_back(linha[0]);
        m_choConta->Append(linha[1] + (linha[2] == "1" ? "" : " (inativa)"));
    }
    if (contas.empty()) {
        throw ERPException(L"Cadastre antes uma conta corrente, em Cadastros > Financeiro.");
    }
    m_choConta->SetSelection(0);
    AdicionarFiltro(m_choConta);
    AdicionarPeriodo();
    const wxDateTime hoje = wxDateTime::Today();
    SetPeriodo(wxDateTime(1, hoje.GetMonth(), hoje.GetYear()), hoje);
    m_lblResumo = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblResumo->SetFont(m_lblResumo->GetFont().Bold());
    GetSizer()->Insert(2, m_lblResumo, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10); // entre os filtros e a tabela

    m_choConta->Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { Repetir(); });
    // Um dialogo aberto sem ShowModal() so se esconderia.
    Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Close(); }, wxID_CANCEL);
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent&) { Destroy(); });
    SetSize(FromDIP(wxSize(1100, 600)));
    CentreOnParent();
    Preparar();
}

std::vector<DataSet::Coluna> FrameExtratoConta::Colunas(void) const
{
    return { { "id", true, L"Código" }, { "data", false, "Data" }, { "tipo", false, "Tipo" }, { "quem", false, "Pessoa ou conta" },
        { "historico", false, L"Histórico" }, { "documento", false, "Documento" }, { "forma", false, "Forma" }, { "entrada", true, "Entrada" },
        { "saida", true, L"Saída" }, { "saldo", true, "Saldo" } };
}

void FrameExtratoConta::MostrarResumo(const wxString& conta, const Periodo& periodo)
{
    const ClassFinanceiro::Resumo resumo = financeiro.Resumir(conta, periodo.de, periodo.ate);
    const auto dinheiro = [](const Decimal& valor) { return FormatarNumero(valor.Texto(2), 2); };
    m_lblResumo->SetLabelText(wxString::Format(L"Saldo anterior: %s     Entradas: %s     Saídas: %s     Saldo final: %s", dinheiro(resumo.anterior),
        dinheiro(resumo.entradas), dinheiro(resumo.saidas), dinheiro(resumo.Final())));
}

DataSet FrameExtratoConta::Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>&)
{
    m_lblResumo->SetLabelText(wxEmptyString); // se falhar, nao fica o de antes
    const Periodo periodo = LerPeriodo();
    const wxString id = contas[m_choConta->GetSelection()], conta = Database()->Escapar(id);

    // Na transferencia, "quem" e a outra conta.
    wxString lancamentos = "SELECT m.id AS id, m.data_pagto AS data, " + financeiro.SqlTipo("m") + " AS tipo, COALESCE(c.nome, p.nome) AS quem, COALESCE(NULLIF(m.historico_pagto, ''), m.historico) AS historico, "
        "COALESCE(NULLIF(m.documento_pagto, ''), m.documento) AS documento, f.nome AS forma, m.valor AS valor, " + ClassFinanceiro::SqlPosicao("m") +
        " AS posicao FROM movimento_financeiro m LEFT JOIN pessoa p ON p.id = m.id_pessoa LEFT JOIN forma_pagamento f ON f.id = m.id_forma_pagamento "
        "LEFT JOIN movimento_financeiro s ON s.id = m.id_transferencia "
        "LEFT JOIN conta_corrente c ON c.id = CASE WHEN m.tipo = 'T' THEN COALESCE(s.id_conta_corrente, m.id_conta_destino) END "
        "WHERE m.id IN (SELECT x.id " + ClassFinanceiro::SqlDoSaldo("x", conta) + ")";
    if (!periodo.de.empty()) {
        lancamentos += " AND m.data_pagto >= " + Database()->Escapar(periodo.de);
    }
    if (!periodo.ate.empty()) {
        lancamentos += " AND m.data_pagto <= " + Database()->Escapar(periodo.ate);
    }

    const wxString filtro = ClassConsultaFinanceira::SqlProcurar(*Database(), texto, { "id", "data", "tipo", "quem", "historico", "documento", "forma" });
    const wxString pagina = "SELECT * FROM (" + lancamentos + ") r" + filtro + " ORDER BY r.data, r.posicao" +
        wxString::Format(" LIMIT %d OFFSET %d", quantidade, pular);
    const wxString posicao = ClassFinanceiro::SqlPosicao("a");
    const DataSet lidos = Database()->Execute("SELECT g.id, g.data, g.tipo, g.quem, g.historico, g.documento, g.forma, g.valor, g.posicao, "
        "(SELECT ROUND(SUM(a.valor), 2) " + ClassFinanceiro::SqlDoSaldo("a", conta) + " AND (a.data_pagto < g.data OR (a.data_pagto = g.data AND " +
        posicao + " <= g.posicao))) FROM (" + pagina + ") g ORDER BY g.data, g.posicao");
    MostrarResumo(id, periodo);

    enum { DATA = 1, VALOR = 7, POSICAO = 8, SALDO = 9 };
    DataSet dados;
    dados.colunas = Colunas();
    for (std::vector<wxString> linha : lidos.linhas) {
        Decimal valor, saldo;
        Decimal::Ler(linha[VALOR], valor);
        Decimal::Ler(linha[SALDO], saldo);
        const bool inicial = linha[POSICAO] == "0"; // so aparece no saldo
        linha[DATA] = DateTextCtrl::DataParaTexto(DateTextCtrl::DataDoJson(linha[DATA]));
        linha[VALOR] = inicial || valor.Sinal() < 0 ? wxString() : FormatarNumero(valor.Texto(2), 2);
        linha[POSICAO] = inicial || valor.Sinal() >= 0 ? wxString() : FormatarNumero((-valor).Texto(2), 2);
        linha[SALDO] = FormatarNumero(saldo.Texto(2), 2);
        dados.linhas.push_back(linha);
    }
    return dados;
}

void FrameExtratoConta::Escolher(void)
{
    if (LinhaAtual() < 0) {
        return;
    }
    try {
        FrameLancamentos::Abrir(this, Database(), Tabela()->GetCellValue(LinhaAtual(), 0));
        Atualizar();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}
