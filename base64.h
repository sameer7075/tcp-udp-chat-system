#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Base64 character table
const char base64_table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

// Encode 3 bytes → 4 Base64 chars
void encode_block(unsigned char in[3], char out[4], int len) {
    out[0] = base64_table[ in[0] >> 2 ];
    out[1] = base64_table[ ((in[0] & 0x03) << 4) | ((len > 1 ? in[1] : 0) >> 4) ];
    out[2] = (len > 1) ? base64_table[ ((in[1] & 0x0F) << 2) | ((len > 2 ? in[2] : 0) >> 6) ] : '=';
    out[3] = (len > 2) ? base64_table[ in[2] & 0x3F ] : '=';
}

// Encode full buffer
char* base64_encode(const unsigned char *data, size_t input_length, size_t *output_length) {
    size_t enc_len = 4 * ((input_length + 2) / 3);
    char *encoded = (char*)malloc(enc_len + 1); // <-- cast added
    if (!encoded) return NULL;

    size_t i, j = 0;
    for (i = 0; i < input_length; i += 3) {
        unsigned char block[3] = {0,0,0};
        int block_len = (i + 3 <= input_length) ? 3 : input_length - i;

        memcpy(block, data + i, block_len);

        char out[4];
        encode_block(block, out, block_len);
        memcpy(encoded + j, out, 4);
        j += 4;
    }

    encoded[enc_len] = '\0';
    if (output_length) *output_length = enc_len;
    return encoded;
}

// Decode single block of 4 chars → 3 bytes
void decode_block(const char in[4], unsigned char out[3]) {
    unsigned char temp[4];
    for (int i = 0; i < 4; i++) {
        if (in[i] >= 'A' && in[i] <= 'Z') temp[i] = in[i] - 'A';
        else if (in[i] >= 'a' && in[i] <= 'z') temp[i] = in[i] - 'a' + 26;
        else if (in[i] >= '0' && in[i] <= '9') temp[i] = in[i] - '0' + 52;
        else if (in[i] == '+') temp[i] = 62;
        else if (in[i] == '/') temp[i] = 63;
        else temp[i] = 0;
    }

    out[0] = (temp[0] << 2) | (temp[1] >> 4);
    out[1] = ((temp[1] & 0x0F) << 4) | (temp[2] >> 2);
    out[2] = ((temp[2] & 0x03) << 6) | temp[3];
}

// Decode full Base64 string
unsigned char* base64_decode(const char *data, size_t input_length, size_t *output_length) {
    if (input_length % 4 != 0) return NULL;

    size_t dec_len = input_length / 4 * 3;
    if (data[input_length - 1] == '=') dec_len--;
    if (data[input_length - 2] == '=') dec_len--;
    unsigned char *decoded = (unsigned char*)malloc(dec_len);

    if (!decoded) return NULL;

    size_t i, j = 0;
    for (i = 0; i < input_length; i += 4) {
        unsigned char out[3];
        decode_block(data + i, out);

        for (int k = 0; k < 3 && j < dec_len; k++)
            decoded[j++] = out[k];
    }

    if (output_length) *output_length = dec_len;
    return decoded;
}