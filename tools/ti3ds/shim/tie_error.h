#ifndef TI3DS_TIE_ERROR_H
#define TI3DS_TIE_ERROR_H
int tiemu_err(int err_code, const char *err_str);
#define handle_error() { if(err) tiemu_err(err, NULL); }
#endif
