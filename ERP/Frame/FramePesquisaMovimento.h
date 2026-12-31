#pragma once

#include "FramePesquisa.h"

// Pesquisa dos lancamentos avulsos e das transferencias, com um periodo. A transferencia aparece uma
// vez so, pela saida dela, com o valor positivo.
class FramePesquisaMovimento : public FramePesquisa
{
protected:
    FramePesquisaMovimento(wxWindow* parent, const wxString& layout, const char* tipo, std::shared_ptr<ClassDatabase> database);

    DataSet Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem) override;
    wxString ProcurarExcluido(const wxString& texto) override { return L"Nenhum lançamento encontrado."; }

private:
    const wxString tipo;

    void AplicarFiltros(const Periodo& periodo);
};

class FramePesquisaLancamentoAvulso : public FramePesquisaMovimento
{
public:
    FramePesquisaLancamentoAvulso(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisaMovimento(parent, "lancamento_avulso", "A", database) {}
};

class FramePesquisaTransferenciaConta : public FramePesquisaMovimento
{
public:
    FramePesquisaTransferenciaConta(wxWindow* parent, std::shared_ptr<ClassDatabase> database)
        : FramePesquisaMovimento(parent, "transferencia_conta", "T", database) {}
};
