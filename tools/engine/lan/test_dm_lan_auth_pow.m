#import <Foundation/Foundation.h>
#import <CommonCrypto/CommonDigest.h>

#include "dm_lan_auth.m"

#include <assert.h>
#include <string.h>

int main(void) {
    @autoreleasepool {
        NSString *hash =
            @"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
        NSString *message = nil;
        NSString *solution = solve_registration_challenge(
            @"registration-test-nonce", hash, @8, &message);
        assert(solution);
        assert(!message);

        NSString *input = [NSString stringWithFormat:
            @"registration-test-nonce:%@:%@", hash, solution];
        unsigned char digest[CC_SHA256_DIGEST_LENGTH];
        CC_SHA256(input.UTF8String, (CC_LONG)input.length, digest);
        assert(digest_has_leading_zero_bits(digest, 8));

        unsigned char zero[CC_SHA256_DIGEST_LENGTH] = {0};
        assert(digest_has_leading_zero_bits(zero, 24));
        unsigned char high_bit[CC_SHA256_DIGEST_LENGTH] = {0x80};
        assert(!digest_has_leading_zero_bits(high_bit, 1));
        puts("ok dm_lan_auth_pow");
    }
    return 0;
}
