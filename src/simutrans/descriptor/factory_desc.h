/*
 * This file is part of the Simutrans project under the Artistic License.
 * (see LICENSE.txt)
 */

#ifndef DESCRIPTOR_FACTORY_DESC_H
#define DESCRIPTOR_FACTORY_DESC_H


#include "obj_desc.h"
#include "building_desc.h"
#include "skin_desc.h"
#include "goods_desc.h"
#include "../dataobj/koord.h"
#include "../tpl/weighted_vector_tpl.h"


#define DEFAULT_FACTORYSMOKE_TIME (2499)
#define DEFAULT_SMOKE_UPLIFT (16)
#define LEGACY_SMOKE_YOFFSET (8)


class checksum_t;

/**
 * this desc will store data specific to each class of fields
 * Fields are xref'ed from skin_desc_t
 */
class field_class_desc_t : public obj_desc_t {
	friend class factory_field_class_reader_t;
	friend class factory_field_group_reader_t; // this is a special case due to desc restructuring

private:
	uint8  snow_image;           // 0 or 1 for snow
	uint16 production_per_field;
	uint16 storage_capacity;
	uint16 spawn_weight;

public:
	static bool is_node_type(obj_type type) { return type == obj_ffldclass; }

	skin_desc_t const* get_images() const { return get_child<skin_desc_t>(0); }
	const char *get_name() const { return get_images()->get_name(); }
	const char *get_copyright() const { return get_images()->get_copyright(); }

	uint8 has_snow_image() const { return snow_image; }
	uint16 get_field_production() const { return production_per_field; }
	uint16 get_storage_capacity() const { return storage_capacity; }
	uint16 get_spawn_weight() const { return spawn_weight; }

	void calc_checksum(checksum_t *chk) const;
};


// this desc now only contains common, shared data regarding fields
class field_group_desc_t : public obj_desc_t {
	friend class factory_field_group_reader_t;

private:
	uint16 probability;     // between 0 ...10000
	uint16 max_fields;      // maximum number of fields around a single factory
	uint16 min_fields;      // minimum number of fields around a single factory
	uint16 start_fields;    // number of fields between min and start_fields to spawn on creation
	uint16 field_classes;   // number of field classes

	weighted_vector_tpl<uint16> field_class_indices;

public:
	static bool is_node_type(obj_type type) { return type == obj_ffield; }

	// fills the array, is only called once during successfully_loaded() after resolve xrefs
	void init_field_class_indices()
	{
		if(  field_classes>0  ) {
			field_class_indices.clear();
			field_class_indices.reserve( field_classes );
			for(  uint16 i=0  ;  i<field_classes  ;  ++i  ) {
				field_class_indices.append( i, get_field_class(i)->get_spawn_weight() );
			}
		}
	}

	uint16 get_probability() const { return probability; }
	uint16 get_max_fields() const { return max_fields; }
	uint16 get_min_fields() const { return min_fields; }
	uint16 get_start_fields() const { return start_fields; }
	uint16 get_field_class_count() const { return field_classes; }
	field_class_desc_t const* get_field_class(uint16 const idx) const { return idx < field_classes ? get_child<field_class_desc_t>(idx) : 0; }
	const weighted_vector_tpl<uint16> &get_field_class_indices() const { return field_class_indices; }

	void calc_checksum(checksum_t *chk) const;
};




/**
 * Smoke objects for factories.
 *
 * Child nodes:
 *  0   SKin
 */
class smoke_desc_t : public obj_desc_t {
	friend class factory_smoke_reader_t;

private:
	koord pos_off;
	koord xy_off;

public:
	static bool is_node_type(obj_type type) { return type == obj_fsmoke; }

	const char *get_name() const { return get_images()->get_name(); }
	const char *get_copyright() const { return get_images()->get_copyright(); }
	skin_desc_t const* get_images() const { return get_child<skin_desc_t>(0); }

	/// Tile in layout 0 of the building.
	koord get_pos_off() const { return pos_off; }

	/// Offset in pixel of a 64 wide tile (depends on OBJECT_OFFSET_STEPS==16).
	koord get_xy_off() const { return xy_off; }
};


/**
 * Information about required goods for production
 *
 * Child nodes:
 *  0   Ware
 */
class factory_supplier_desc_t : public obj_desc_t {
	friend class factory_supplier_reader_t;

private:
	uint16  capacity;
	uint16  supplier_count;
	uint16  consumption;

public:
	static bool is_node_type(obj_type type) { return type == obj_fsupplier; }

	goods_desc_t const* get_input_type() const { return get_child<goods_desc_t>(0); }
	uint16 get_capacity() const { return capacity; }
	uint16 get_supplier_count() const { return supplier_count; }
	uint16 get_consumption() const { return consumption; }
	void calc_checksum(checksum_t *chk) const;
};


/**
 * Information about produced goods of a factory
 *
 * Child nodes:
 *  0   Ware
 */
class factory_product_desc_t : public obj_desc_t {
	friend class factory_product_reader_t;

private:
	uint16 capacity;

	/**
	 * How much of this product is derived from one unit of factory
	 * production? 256 means 1.0
	 */
	uint16 factor;

public:
	static bool is_node_type(obj_type type) { return type == obj_fproduct; }

	goods_desc_t const* get_output_type() const { return get_child<goods_desc_t>(0); }
	uint16 get_capacity() const { return capacity; }
	uint16 get_factor() const { return factor; }
	void calc_checksum(checksum_t *chk) const;
};


/**
 * Factory.
 *
 * Child nodes:
 *  0   House descriptor
 *  1   Smoke descriptor
 *  2   Supplier descriptor 1
 *  3   Supplier descriptor 2
 * ... ...
 *  n+1 Supplier descriptor n
 *  n+2 Consumer descriptor 1
 *  n+3 Consumer descriptor 2
 * ... ...
 */
class factory_desc_t : public obj_desc_t {
	friend class factory_reader_t;

public:
	enum site_t : uint16 {
		Land,
		Water,
		City,
		river,
		shore,
		forest
	};

private:
	site_t placement            = site_t::Land;
	uint16 productivity         = 0;
	uint16 range                = 0;
	uint16 distribution_weight  = 0;    // probability of construction of this factory
	uint8  color                = 0;
	uint8  electricity_producer = 0xFF; // 0=no,1=yes, 0xFF=unknown
	uint8  fields               = 0;    // only if there are any ...
	uint16 supplier_count       = 0;
	uint16 product_count        = 0;
	uint16 pax_level            = 12;
	uint16 expand_probability   = 0;
	uint16 expand_minimum       = 0;
	uint16 expand_range         = 0;
	uint16 expand_times         = 0;
	uint16 electric_boost       = 256;
	uint16 pax_boost            = 0;
	uint16 mail_boost           = 0;
	uint16 electric_demand      = 65535;
	uint16 pax_demand           = 65535;
	uint16 mail_demand          = 65535;
	uint16 smokeuplift          = 0;
	uint16 smokelifetime        = 0;
	/// One per layout, as a tile and an offset in the images of that layout.
	/// The pak names the first smokerotations, correct_smoke() the rest.
	koord  smoketile[6];
	koord  smokeoffset[6];
	uint8  smokerotations       = 0;
	sint8  sound_id             = 0;
	uint32 sound_interval       = 0;

	/// Moves smoke of @p layout that is on no tile of the building to the nearest.
	void move_smoke_inside(uint8 layout);

public:
	const char *get_name() const { return get_building()->get_name(); }
	const char *get_copyright() const { return get_building()->get_copyright(); }
	building_desc_t  const* get_building()  const { return get_child<building_desc_t>(0); }

	smoke_desc_t const* get_smoke() const { return get_optional_child<smoke_desc_t>(1); }
	/// Gives every layout of the building smoke, on one of its tiles.
	void correct_smoke();
	koord get_smoketile( uint8 layout ) const { return smoketile[ layout%lengthof(smoketile) ]; }
	koord get_smokeoffset( uint8 layout ) const { return smokeoffset[ layout%lengthof(smokeoffset) ]; }
	uint16 get_smokeuplift() const { return smokeuplift; }
	uint16 get_smokelifetime() const { return smokelifetime; }

	// we must take care, for the case of no producer/consumer
	const factory_supplier_desc_t *get_supplier(uint16 i) const
	{
		return i < supplier_count ? get_child<factory_supplier_desc_t>(2 + i) : 0;
	}
	const factory_product_desc_t *get_product(uint16 i) const
	{
		return i < product_count ? get_child<factory_product_desc_t>(2 + supplier_count + i) : 0;
	}
	const field_group_desc_t *get_field_group() const {
		if(!fields) {
			return NULL;
		}
		return get_child<field_group_desc_t>(2 + supplier_count + product_count);
	}

	bool is_consumer_only() const { return product_count    == 0; }
	bool is_producer_only() const { return supplier_count == 0; }

	uint16 get_supplier_count() const { return supplier_count; }
	uint16 get_product_count() const { return product_count; }

	/* where to built */
	site_t get_placement() const { return placement; }
	uint16 get_distribution_weight() const { return distribution_weight; }

	PIXVAL get_color() const { return gfx->palette_lookup(color); }

	void set_productivity(uint16 p) { productivity=p; }
	uint16 get_productivity() const { return productivity; }
	uint16 get_range() const { return range; }

	/* level for mail and passenger generation */
	uint16 get_pax_level() const { return pax_level; }

	bool is_electricity_producer() const { return electricity_producer; }

	uint16 get_expand_probability() const { return expand_probability; }
	uint16 get_expand_minimum() const { return expand_minimum; }
	uint16 get_expand_range() const { return expand_range; }
	uint16 get_expand_times() const { return expand_times; }

	uint16 get_electric_boost() const { return electric_boost; }
	uint16 get_pax_boost() const { return pax_boost; }
	uint16 get_mail_boost() const { return mail_boost; }
	uint16 get_electric_demand() const { return electric_demand; }
	uint16 get_pax_demand() const { return pax_demand; }
	uint16 get_mail_demand() const { return mail_demand; }

	// more effects when producing
	sint8 get_sound() const { return sound_id; }
	uint32 get_sound_interval_ms() const { return sound_interval; }

	void calc_checksum(checksum_t *chk) const;
};

#endif
