#pragma once

#include "ClassConsultaFinanceira.h"
#include "EmpresaChoice.h"
#include "FramePesquisa.h"

// Posicao financeira de cada pessoa: o que ela deve e o que a empresa deve a ela, vencido e a vencer, e o que foi recebido
// e pago no periodo. Usa a FramePesquisa pela procura e pelas paginas, e fica aberta: o botao Ver lancamentos mostra os da
// pessoa da linha. A conta corrente da pessoa (pessoa_conta_corrente) e outra coisa, e nao entra.
class FramePosicaoPessoa : public FramePesquisa
{
public:
    FramePosicaoPessoa(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    DataSet Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem) override;
    std::vector<DataSet::Coluna> Colunas(void) const override;
    bool TemRegistros(void) override { return true; } // pode abrir antes do primeiro
    wxString ProcurarExcluido(const wxString& texto) override;
    void Escolher(void) override;

private:
    const ClassConsultaFinanceira consulta;
    EmpresaChoice* m_choEmpresa;
    wxChoice* m_choMostrar;
    wxStaticText* m_lblResumo;
};
