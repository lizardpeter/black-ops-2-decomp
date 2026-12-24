// game/*_fields.cpp, Store build: the tables of fields scripts read and set on a kind of object, and what a setter gets.
#pragma once
#ifdef T6_STORE
struct gentity_t;
struct gclient_t;
struct actor_t;
struct sentient_t;

struct ScriptField  // name made up: the part every kind's table entry starts with
{
	const char *name;
	unsigned int constId;
	int ofs;
	int size[1];
	int type;  // fieldtype_t
};
struct client_fields_s : ScriptField
{
	unsigned int whichbits;
	void (*setter)(gclient_t *, const client_fields_s *);
	void (*getter)(gclient_t *, const client_fields_s *);
};
struct vehicle_fields_s : ScriptField
{
	unsigned int whichbits;
	void (*setter)(gentity_t *, const vehicle_fields_s *);
	void (*getter)(gentity_t *, const vehicle_fields_s *);
};
struct actor_fields_s : ScriptField
{
	void (*setter)(actor_t *, const actor_fields_s *);
	void (*getter)(actor_t *, const actor_fields_s *);
};
struct sentient_fields_s : ScriptField
{
	void (*setter)(sentient_t *, const sentient_fields_s *);
	void (*getter)(sentient_t *, const sentient_fields_s *);
};
static_assert(sizeof(client_fields_s) == 0x30 && sizeof(vehicle_fields_s) == 0x30 && sizeof(actor_fields_s) == 0x28, "fields");
#endif
