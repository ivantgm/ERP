#include "FramePesquisaMovimento.h"

FramePesquisaMovimento::FramePesquisaMovimento(wxWindow* parent, const wxString& layout, const char* tipo, std::shared_ptr<ClassDatabase> database)
    : FramePesquisa(parent, layout, database), tipo(tipo)
{
    AplicarFiltros({}); // para TemRegistros()
    AdicionarPeriodo();
    SetSize(FromDIP(wxSize(1000, 540)));
    CentreOnParent();
}

void FramePesquisaMovimento::AplicarFiltros(const Periodo& periodo)
{
    std::vector<ClassCadastro::Filtrado> filtros = { { "tipo", tipo }, { "id_transferencia", wxEmptyString, "IS NULL" } };
    if (!periodo.de.empty()) {
        filtros.push_back({ "data_pagto", periodo.de, ">=" });
    }
    if (!periodo.ate.empty()) {
        filtros.push_back({ "data_pagto", periodo.ate, "<=" });
    }
    Cadastro().Filtrar(filtros);
}

DataSet FramePesquisaMovimento::Buscar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem)
{
    AplicarFiltros(LerPeriodo());
    DataSet dados = FramePesquisa::Buscar(texto, pular, quantidade, ordem);
    if (tipo == "T") { // no banco, o valor da saida e negativo
        const std::vector<DataSet::Coluna> colunas = Colunas();
        for (auto& linha : dados.linhas) {
            for (size_t i = 0; i < colunas.size(); i++) {
                if (colunas[i].nome == "valor" && linha[i].StartsWith("-")) {
                    linha[i].Remove(0, 1);
                }
            }
        }
    }
    return dados;
}
