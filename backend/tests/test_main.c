#include "unity.h"

#include "jwt.h"
#include "util/strings.h"
#include "validate.h"

#include <string.h>

void setUp(void)
{
}

void tearDown(void)
{
}

static void test_strlcpy_copies_string(void)
{
    char buffer[16];
    const size_t length = cc_strlcpy(buffer, "crosscart", sizeof buffer);

    TEST_ASSERT_EQUAL_UINT(9, (unsigned)length);
    TEST_ASSERT_EQUAL_STRING("crosscart", buffer);
}

static void test_strlcpy_truncates_and_terminates(void)
{
    char buffer[5];
    const size_t length = cc_strlcpy(buffer, "abcdef", sizeof buffer);

    TEST_ASSERT_EQUAL_UINT(6, (unsigned)length);
    TEST_ASSERT_EQUAL_STRING("abcd", buffer);
}

static void test_strlcpy_zero_size(void)
{
    char buffer[1] = { 'x' };
    const size_t length = cc_strlcpy(buffer, "abc", 0);

    TEST_ASSERT_EQUAL_UINT(3, (unsigned)length);
    TEST_ASSERT_EQUAL_INT('x', buffer[0]);
}

static void test_str_ieq(void)
{
    TEST_ASSERT_TRUE(cc_str_ieq("PostgreSQL", "postgresql"));
    TEST_ASSERT_FALSE(cc_str_ieq("postgres", "postgresql"));
    TEST_ASSERT_FALSE(cc_str_ieq("", "x"));
}

static void test_json_escape_plain_text(void)
{
    char output[64];
    TEST_ASSERT_EQUAL_INT(0, cc_json_escape("Vitamin C 1000mg", output, sizeof output));
    TEST_ASSERT_EQUAL_STRING("Vitamin C 1000mg", output);
}

static void test_json_escape_quotes_and_controls(void)
{
    char output[64];
    TEST_ASSERT_EQUAL_INT(0, cc_json_escape("a\"b\\c\n\t\x01", output, sizeof output));
    TEST_ASSERT_EQUAL_STRING("a\\\"b\\\\c\\n\\t\\u0001", output);
}

static void test_json_escape_utf8_passthrough(void)
{
    char output[64];
    TEST_ASSERT_EQUAL_INT(0, cc_json_escape("ভিটামিন", output, sizeof output));
    TEST_ASSERT_EQUAL_STRING("ভিটামিন", output);
}

static void test_json_escape_too_small(void)
{
    char output[4];
    TEST_ASSERT_EQUAL_INT(-1, cc_json_escape("abcd", output, sizeof output));
    TEST_ASSERT_EQUAL_STRING("", output);
}

static void test_email_validation(void)
{
    TEST_ASSERT_TRUE(cc_validate_email("person@example.com"));
    TEST_ASSERT_TRUE(cc_validate_email("first.last+tag@sub.example.co.uk"));
    TEST_ASSERT_FALSE(cc_validate_email("plainaddress"));
    TEST_ASSERT_FALSE(cc_validate_email("a@@example.com"));
    TEST_ASSERT_FALSE(cc_validate_email("a@example"));
    TEST_ASSERT_FALSE(cc_validate_email("a b@example.com"));
    TEST_ASSERT_FALSE(cc_validate_email("a@-example.com"));
    TEST_ASSERT_FALSE(cc_validate_email("a@example-.com"));
    TEST_ASSERT_FALSE(cc_validate_email("a@example..com"));
    TEST_ASSERT_FALSE(cc_validate_email(".a@example.com"));
}

static void test_email_normalization(void)
{
    char output[256];
    TEST_ASSERT_EQUAL_INT(
        0,
        cc_normalize_email("  User.Name+tag@Example.COM  ", output, sizeof output)
    );
    TEST_ASSERT_EQUAL_STRING("user.name+tag@example.com", output);
}

static void test_phone_normalization(void)
{
    char output[16];

    TEST_ASSERT_EQUAL_INT(0, cc_normalize_phone("01712345678", output, sizeof output));
    TEST_ASSERT_EQUAL_STRING("+8801712345678", output);

    TEST_ASSERT_EQUAL_INT(0, cc_normalize_phone("8801712345678", output, sizeof output));
    TEST_ASSERT_EQUAL_STRING("+8801712345678", output);

    TEST_ASSERT_EQUAL_INT(0, cc_normalize_phone("+880 171-234-5678", output, sizeof output));
    TEST_ASSERT_EQUAL_STRING("+8801712345678", output);

    TEST_ASSERT_EQUAL_INT(0, cc_normalize_phone("(017) 1234 5678", output, sizeof output));
    TEST_ASSERT_EQUAL_STRING("+8801712345678", output);

    TEST_ASSERT_EQUAL_INT(-1, cc_normalize_phone("01212345678", output, sizeof output));
    TEST_ASSERT_EQUAL_INT(-1, cc_normalize_phone("0171234567", output, sizeof output));
    TEST_ASSERT_EQUAL_INT(-1, cc_normalize_phone("01712abc678", output, sizeof output));
    TEST_ASSERT_EQUAL_INT(-1, cc_normalize_phone("", output, sizeof output));
}

static void test_password_policy(void)
{
    TEST_ASSERT_TRUE(cc_validate_password("12345678"));
    TEST_ASSERT_TRUE(cc_validate_password("correct horse battery staple"));
    TEST_ASSERT_FALSE(cc_validate_password("1234567"));
    TEST_ASSERT_FALSE(cc_validate_password(""));
}

static void test_utf8_length(void)
{
    size_t length = 0;
    char invalid[] = { (char)0xc3, '\0' };

    TEST_ASSERT_EQUAL_INT(0, cc_utf8_length("hello", &length));
    TEST_ASSERT_EQUAL_UINT(5, (unsigned)length);

    TEST_ASSERT_EQUAL_INT(0, cc_utf8_length("\xc3\xa9", &length));
    TEST_ASSERT_EQUAL_UINT(1, (unsigned)length);

    TEST_ASSERT_EQUAL_INT(-1, cc_utf8_length(invalid, &length));
}

static void test_uuid_and_slug_validation(void)
{
    TEST_ASSERT_TRUE(cc_validate_uuid("123e4567-e89b-12d3-a456-426614174000"));
    TEST_ASSERT_FALSE(cc_validate_uuid("123e4567e89b12d3a456426614174000"));
    TEST_ASSERT_FALSE(cc_validate_uuid("123e4567-e89b-12d3-a456-42661417400z"));

    TEST_ASSERT_TRUE(cc_validate_slug("vitamin-d3-k2"));
    TEST_ASSERT_FALSE(cc_validate_slug("Vitamin-D3"));
    TEST_ASSERT_FALSE(cc_validate_slug("-vitamin"));
    TEST_ASSERT_FALSE(cc_validate_slug("vitamin--d3"));
}

static void test_base64url_round_trip(void)
{
    const unsigned char bytes[] = { 0xfb, 0xff };
    char encoded[16];
    unsigned char decoded[8];
    size_t decoded_length = 0;

    TEST_ASSERT_EQUAL_INT(0, cc_jwt_base64url_encode(bytes, sizeof bytes, encoded, sizeof encoded));
    TEST_ASSERT_EQUAL_STRING("-_8", encoded);

    TEST_ASSERT_EQUAL_INT(
        0,
        cc_jwt_base64url_decode(encoded, decoded, sizeof decoded, &decoded_length)
    );
    TEST_ASSERT_EQUAL_UINT(2, (unsigned)decoded_length);
    TEST_ASSERT_EQUAL_UINT8(0xfb, decoded[0]);
    TEST_ASSERT_EQUAL_UINT8(0xff, decoded[1]);
}

static void test_jwt_round_trip(void)
{
    const char *secret = "0123456789abcdef0123456789abcdef";
    char token[2048];
    cc_jwt_claims claims;

    TEST_ASSERT_EQUAL_INT(
        0,
        cc_jwt_encode_hs256(
            secret,
            "123e4567-e89b-12d3-a456-426614174000",
            "customer",
            "123e4567-e89b-12d3-a456-426614174001",
            60,
            token,
            sizeof token
        )
    );

    TEST_ASSERT_EQUAL_INT(CC_JWT_OK, cc_jwt_verify_hs256(secret, token, &claims));
    TEST_ASSERT_EQUAL_STRING("123e4567-e89b-12d3-a456-426614174000", claims.sub);
    TEST_ASSERT_EQUAL_STRING("customer", claims.role);
    TEST_ASSERT_EQUAL_STRING("123e4567-e89b-12d3-a456-426614174001", claims.sid);
    TEST_ASSERT_TRUE(claims.exp > claims.iat);

    TEST_ASSERT_EQUAL_INT(
        CC_JWT_INVALID,
        cc_jwt_verify_hs256("fedcba9876543210fedcba9876543210", token, &claims)
    );
}

static void test_jwt_rejects_tampering_and_expiry(void)
{
    const char *secret = "0123456789abcdef0123456789abcdef";
    char token[2048];
    char tampered[2048];
    cc_jwt_claims claims;

    TEST_ASSERT_EQUAL_INT(
        0,
        cc_jwt_encode_hs256(
            secret,
            "123e4567-e89b-12d3-a456-426614174000",
            "customer",
            NULL,
            60,
            token,
            sizeof token
        )
    );

    const size_t tampered_length = strlen(token);
    memcpy(tampered, token, tampered_length + 1);
    tampered[tampered_length - 1] = tampered[tampered_length - 1] == 'A' ? 'B' : 'A';
    TEST_ASSERT_EQUAL_INT(CC_JWT_INVALID, cc_jwt_verify_hs256(secret, tampered, &claims));

    TEST_ASSERT_EQUAL_INT(
        0,
        cc_jwt_encode_hs256(
            secret,
            "123e4567-e89b-12d3-a456-426614174000",
            "customer",
            NULL,
            -10,
            token,
            sizeof token
        )
    );
    TEST_ASSERT_EQUAL_INT(CC_JWT_EXPIRED, cc_jwt_verify_hs256(secret, token, &claims));
}

int main(void)
{
    UNITY_BEGIN();

    RUN_TEST(test_strlcpy_copies_string);
    RUN_TEST(test_strlcpy_truncates_and_terminates);
    RUN_TEST(test_strlcpy_zero_size);
    RUN_TEST(test_str_ieq);
    RUN_TEST(test_json_escape_plain_text);
    RUN_TEST(test_json_escape_quotes_and_controls);
    RUN_TEST(test_json_escape_utf8_passthrough);
    RUN_TEST(test_json_escape_too_small);
    RUN_TEST(test_email_validation);
    RUN_TEST(test_email_normalization);
    RUN_TEST(test_phone_normalization);
    RUN_TEST(test_password_policy);
    RUN_TEST(test_utf8_length);
    RUN_TEST(test_uuid_and_slug_validation);
    RUN_TEST(test_base64url_round_trip);
    RUN_TEST(test_jwt_round_trip);
    RUN_TEST(test_jwt_rejects_tampering_and_expiry);

    return UNITY_END();
}
