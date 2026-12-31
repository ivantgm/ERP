#include "FrameLancamentos.h"
#include "ClassConsultaFinanceira.h"
#include "ClassFinanceiro.h"
#include "ClassUsuario.h"
#include "FrameCadastroContaCorrente.h"
#include "FrameCadastroContaPagar.h"
#include "FrameCadastroContaReceber.h"
#include "FrameCadastroLancamentoAvulso.h"
#include "FrameCadastroTransferenciaConta.h"
#include "Util.h"

FrameLancamentos::FrameLancamentos(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& titulo, const wxString& sql)
    : FramePesquisa(parent, "lancamento_avulso", database), sql(sql)
{
    SetTitle(titulo);
    SetRotuloEscolher("A&brir...");
    FindWindow(wxID_CANCEL)->SetLabel("&Fechar");
    Tabela()->SetNomeArquivo(L"Lançamentos");
    m_lblTotal = new wxStaticText(this, wxID_ANY, wxEmptyString);
    m_lblTotal->SetFont(m_lblTotal->GetFont().Bold());
    AdicionarFiltro(m_lblTotal);
    SetSize(FromDIP(wxSize(1040, 560)));
    CentreOnParent();
}

std::vector<DataSet::Coluna> FrameLancamentos::Colunas(void) const
{
    return { { "id", true, L"Código" }, { "tipo", false, "Tipo" }, { "data_vencimento", false, "Vencimento" }, { "data_pagto", false, "Baixa" },
        { "quem", false, "Pessoa" }, { "historico", false, L"Histórico" }, { "documento", false, "Documento" }, { "conta", false, "Conta corrente" },
        { "valor", true, "Valor" } };
}

DataSet FrameLancamentos::Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>&)
{
    m_lblTotal->SetLabelText(wxEmptyString); // se falhar, nao fica o de antes
    const wxString lancamentos = "(SELECT m.id AS id, " + ClassFinanceiro(*Database()).SqlTipo("m") + " AS tipo, m.data_vencimento AS data_vencimento, "
        "m.data_pagto AS data_pagto, p.nome AS quem, m.historico AS historico, COALESCE(NULLIF(m.documento_pagto, ''), m.documento) AS documento, "
        "c.nome AS conta, l.valor AS valor, COALESCE(m.data_pagto, m.data_prevista, m.data_vencimento) AS dia FROM (" + sql + ") l "
        "JOIN movimento_financeiro m ON m.id = l.id LEFT JOIN pessoa p ON p.id = m.id_pessoa LEFT JOIN conta_corrente c ON c.id = m.id_conta_corrente) r" +
        ClassConsultaFinanceira::SqlProcurar(*Database(), texto, { "id", "tipo", "data_vencimento", "data_pagto", "quem", "historico", "documento", "conta" });
    const DataSet total = Database()->Execute("SELECT COUNT(*), ROUND(COALESCE(SUM(r.valor), 0), 2) FROM " + lancamentos);
    DataSet dados = Database()->Execute("SELECT r.id, r.tipo, r.data_vencimento, r.data_pagto, r.quem, r.historico, r.documento, r.conta, "
        "ROUND(r.valor, 2) FROM " + lancamentos + wxString::Format(" ORDER BY r.dia, r.id LIMIT %d OFFSET %d", quantidade, pular));
    enum { VENCIMENTO = 2, PAGAMENTO = 3, VALOR = 8 };
    for (auto& linha : dados.linhas) {
        for (const size_t coluna : { VENCIMENTO, PAGAMENTO }) {
            linha[coluna] = linha[coluna].empty() ? wxString() : DateTextCtrl::DataParaTexto(DateTextCtrl::DataDoJson(linha[coluna]));
        }
        linha[VALOR] = FormatarNumero(linha[VALOR], 2);
    }
    m_lblTotal->SetLabelText(wxString::Format(L"Lançamentos: %s     Total: %s", total.linhas[0][0], FormatarNumero(total.linhas[0][1], 2)));
    return dados;
}

void FrameLancamentos::Escolher(void)
{
    if (LinhaAtual() < 0) {
        return;
    }
    try {
        Abrir(this, Database(), Tabela()->GetCellValue(LinhaAtual(), 0));
        Atualizar();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FrameLancamentos::Abrir(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& id)
{
    // Os juros, o desconto e a tarifa abrem a conta paga, e a entrada de uma transferencia, a saida.
    const DataSet dados = database->Execute("SELECT COALESCE(o.id, m.id), COALESCE(o.tipo, m.tipo), m.id_conta_corrente FROM movimento_financeiro m "
        "LEFT JOIN movimento_financeiro o ON o.id = COALESCE(m.id_titulo, m.id_transferencia) WHERE m.id = " + database->Escapar(id));
    if (dados.linhas.empty()) {
        throw ERPException(L"Este lançamento não existe mais.");
    }
    const wxString chave = dados.linhas[0][0], tipo = dados.linhas[0][1];
    const auto abrir = [&](const char* permissao, const wxString& nome, const std::function<FrameCadastro*(void)>& criar, const wxString& registro) {
        if (!ClassUsuario(*database).Pode(permissao)) {
            throw ERPException(wxString::Format(L"Seu usuário não tem acesso a %s.", nome));
        }
        criar()->ShowModal(registro);
    };
    if (tipo == "P") {
        abrir("contas_pagar", "Contas a pagar", [&] { return new FrameCadastroContaPagar(parent, database); }, chave);
    }
    else if (tipo == "R") {
        abrir("contas_receber", "Contas a receber", [&] { return new FrameCadastroContaReceber(parent, database); }, chave);
    }
    else if (tipo == "T") {
        abrir("transferencias_contas", L"Transferências entre contas", [&] { return new FrameCadastroTransferenciaConta(parent, database); }, chave);
    }
    else if (tipo == "I") {
        abrir("contas_correntes", "Contas correntes", [&] { return new FrameCadastroContaCorrente(parent, database); }, dados.linhas[0][2]);
    }
    else {
        abrir("lancamentos_avulsos", L"Lançamentos avulsos", [&] { return new FrameCadastroLancamentoAvulso(parent, database); }, chave);
    }
}
