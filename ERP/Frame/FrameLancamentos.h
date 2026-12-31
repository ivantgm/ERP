#pragma once

#include "FramePesquisa.h"

// Lista dos lancamentos que formam um numero de uma consulta (ver ClassConsultaFinanceira). O botao Abrir mostra o
// cadastro do lancamento da linha. O valor e so a parte dele que entrou no numero, como a de um rateio.
class FrameLancamentos : public FramePesquisa
{
public:
    // "sql" e um SELECT com as colunas "id" e "valor".
    FrameLancamentos(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& titulo, const wxString& sql);

    // Mostra o lancamento no cadastro dele. Lanca ERPException se nao existir mais ou sem a permissao.
    static void Abrir(wxWindow* parent, std::shared_ptr<ClassDatabase> database, const wxString& id);

protected:
    DataSet Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem) override;
    std::vector<DataSet::Coluna> Colunas(void) const override;
    bool TemRegistros(void) override { return true; }
    wxString ProcurarExcluido(const wxString& texto) override { return L"Nenhum lançamento encontrado."; }
    void Escolher(void) override;

private:
    const wxString sql;
    wxStaticText* m_lblTotal;
};
