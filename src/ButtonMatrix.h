#pragma once

// Prefix of virtual RFID-cards that are triggered by the button-matrix (full id: 90010000XXYY)
#define BUTTON_MATRIX_RFID_PREFIX "90010000"

void ButtonMatrix_Init(void);
void ButtonMatrix_Cyclic(void);
