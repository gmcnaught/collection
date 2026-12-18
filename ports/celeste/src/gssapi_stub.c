/* gssapi_stub.c: libgssapi_krb5.so.2, which Mono's libmono-native.so needs and the MiSTer has not. Celeste never
 * authenticates over a network; every function fails (GSS_S_FAILURE), every OID is NULL. The symbols carry MIT
 * Kerberos' version, gssapi_krb5_2_MIT (gssapi_stub.map), as libmono-native.so asks for them.
 *
 *   arm-linux-gnueabihf-gcc -O2 -shared -fPIC -Wl,-soname,libgssapi_krb5.so.2 -Wl,--version-script=gssapi_stub.map \
 *       -o libgssapi_krb5.so.2 gssapi_stub.c */
#define FAIL(name) unsigned name(void) { return 13u << 16; }
FAIL(gss_accept_sec_context)
FAIL(gss_acquire_cred)
FAIL(gss_acquire_cred_with_password)
FAIL(gss_delete_sec_context)
FAIL(gss_display_name)
FAIL(gss_display_status)
FAIL(gss_import_name)
FAIL(gss_indicate_mechs)
FAIL(gss_init_sec_context)
FAIL(gss_inquire_context)
FAIL(gss_oid_equal)
FAIL(gss_release_buffer)
FAIL(gss_release_cred)
FAIL(gss_release_name)
FAIL(gss_release_oid_set)
FAIL(gss_unwrap)
FAIL(gss_wrap)
void *gss_mech_krb5, *GSS_C_NT_USER_NAME, *GSS_C_NT_HOSTBASED_SERVICE;
