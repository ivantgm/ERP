#pragma once

#include <wx/string.h>

// Comandos que preenchem as tabelas com os codigos oficiais, em SQLite e MySQL. Os do NCM
// estao em DadosNCM.h.
wxString SqlInserirCFOP(void);
wxString SqlInserirCNAE(void);
wxString SqlInserirClassTrib(void);   // IBS e CBS
wxString SqlInserirClassTribIS(void); // Imposto Seletivo
